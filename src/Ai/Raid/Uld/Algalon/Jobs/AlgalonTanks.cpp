/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonTanks.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <tuple>
#include <vector>

#include "AiObjectContext.h"
#include "AlgalonBigBang.h"
#include "AlgalonCommon.h"
#include "Creature.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "SharedDefines.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
std::vector<Player*> WantedSwapPair(std::vector<Player*> const& tanks)
{
    std::vector<Player*> bots;
    std::copy_if(tanks.begin(), tanks.end(), std::back_inserter(bots), IsBot);
    std::vector<Player*> pair = bots.size() >= 2 ? bots : tanks;
    if (pair.size() > 2)
        pair.resize(2);

    return pair;
}

bool DefensiveHandoverDue(AlgalonEncounterState const& state, Player* holder, Player* taker, uint32 now)
{
    if (!state.disperser.IsEmpty() || !IsBot(holder) || !IsBot(taker) ||
        GetAlgalonPhasePunchStacks(taker) > ULDUAR_ALGALON_HANDOVER_PARTNER_STACKS ||
        !BigBangDueWithin(state, ULDUAR_ALGALON_EARLY_SWAP_SECONDS, now))
        return false;

    int32 const untilNeeded = static_cast<int32>(state.nextBigBangMs - now) +
                              static_cast<int32>(ULDUAR_ALGALON_BIG_BANG_CAST_MS) - ULDUAR_ALGALON_SOAK_DEFENSIVE_MS;
    uint32 const within = static_cast<uint32>(std::max(0, untilNeeded));
    return !ReadyTankDefensive(holder, true, within) && ReadyTankDefensive(taker, true, within);
}
}

std::vector<Player*> OrderedTanks(Player* bot)
{
    std::vector<Player*> tanks;
    auto add = [&tanks](Player* tank)
    {
        if (tank && std::find(tanks.begin(), tanks.end(), tank) == tanks.end())
            tanks.push_back(tank);
    };

    add(GetGroupMainTank(bot));
    for (uint8 index = 0; index < 3; ++index)
        add(GetGroupAssistTank(bot, index));

    return tanks;
}

void EnsureSwapPair(Player* bot, Creature* boss, AlgalonEncounterState& state, std::vector<Player*> const& tanks)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    bool const fighting = boss->IsInCombat();
    std::vector<ObjectGuid> leaving;
    for (ObjectGuid const& guid : state.swapPair)
    {
        Player* member = FindGroupMember(group, guid);
        if (!member || (fighting && !InFight(member)))
            leaving.push_back(guid);
    }

    std::vector<Player*> const wanted = WantedSwapPair(tanks);
    if (!fighting)
    {
        for (ObjectGuid const& guid : state.swapPair)
        {
            auto const same = [&guid](Player* tank) { return tank->GetGUID() == guid; };
            if (std::none_of(wanted.begin(), wanted.end(), same))
                leaving.push_back(guid);
        }
    }

    for (ObjectGuid const& guid : leaving)
        state.swapPair.erase(guid);

    std::vector<Player*> candidates = wanted;
    if (fighting)
    {
        candidates.clear();
        std::copy_if(tanks.begin(), tanks.end(), std::back_inserter(candidates), IsBot);
        std::copy_if(tanks.begin(), tanks.end(), std::back_inserter(candidates),
                     [](Player* tank) { return !IsBot(tank); });
    }

    for (Player* tank : candidates)
    {
        if (state.swapPair.size() >= 2)
            break;

        if (InFight(tank))
            state.swapPair.insert(tank->GetGUID());
    }
}

bool SwapDue(AlgalonEncounterState const& state, Player* holder, Player* taker, uint32 now)
{
    uint8 const own = GetAlgalonPhasePunchStacks(taker);
    uint8 const theirs = GetAlgalonPhasePunchStacks(holder);
    if (own >= ULDUAR_ALGALON_PHASE_PUNCH_SWAP_STACKS)
        return false;

    if (theirs >= ULDUAR_ALGALON_PHASE_PUNCH_SWAP_STACKS || DefensiveHandoverDue(state, holder, taker, now))
        return true;

    return state.disperser.IsEmpty() && theirs >= ULDUAR_ALGALON_EARLY_SWAP_STACKS &&
           own <= ULDUAR_ALGALON_EARLY_SWAP_PARTNER_STACKS &&
           BigBangDueWithin(state, ULDUAR_ALGALON_EARLY_SWAP_SECONDS, now);
}

void CallHumanTank(Group* group, PlayerbotAI* botAI, Creature* boss, AlgalonEncounterState& state, uint32 now)
{
    if (state.bigBangCasting || state.tauntsHeld ||
        (state.lastTankCallMs && getMSTimeDiff(state.lastTankCallMs, now) < ULDUAR_ALGALON_TANK_CALL_MS))
        return;

    Player* holder = BossHolder(boss);
    if (!holder || !state.swapPair.count(holder->GetGUID()))
    {
        Player* pickup = GetAlgalonPickupTank(botAI);
        Player* sender = FindTracker(group);
        if (!pickup || IsBot(pickup) || !sender)
            return;

        std::string const on = holder ? " he is on " + holder->GetName() : " he is loose";
        SendAlgalonCall(sender, pickup->GetName() + ", taunt Algalon now:" + on);
        state.lastTankCallMs = now;
        return;
    }

    if (!IsBot(holder) || !CanStayOut(holder))
        return;

    Player* partner = PairPartner(group, state, holder);
    if (!partner || IsBot(partner) || !CanStayOut(partner) || !SwapDue(state, holder, partner, now))
        return;

    SendAlgalonCall(holder, partner->GetName() + ", taunt Algalon now: " + holder->GetName() + " has " +
                        std::to_string(GetAlgalonPhasePunchStacks(holder)) + " Phase Punch stacks");
    state.lastTankCallMs = now;
}

bool HolderStepsOut(AlgalonEncounterState const& state, uint32 now)
{
    return !state.unreachable.IsEmpty() &&
           getMSTimeDiff(state.unreachableSinceMs, now) >= ULDUAR_ALGALON_UNREACH_GRACE_MS;
}

void TrackUnreachable(Group* group, Creature* boss, AlgalonEncounterState& state, uint32 now)
{
    ObjectGuid const flagged = boss->GetCannotReachTarget();
    if (state.unreachable.IsEmpty())
        state.unreachableSinceMs = now;

    state.unreachable = flagged;
    Player* holder = BossHolder(boss);
    Player* sender = FindTracker(group);
    if (!HolderStepsOut(state, now) || !sender || !holder || IsBot(holder) ||
        !state.swapPair.count(holder->GetGUID()) ||
        (state.lastTankCallMs && getMSTimeDiff(state.lastTankCallMs, now) < ULDUAR_ALGALON_TANK_CALL_MS))
        return;

    SendAlgalonCall(sender, holder->GetName() + ", step away from Algalon until he follows: he is evading");
    state.lastTankCallMs = now;
}

bool AlgalonInOpener(PlayerbotAI* botAI)
{
    AlgalonEncounterState const* state = FindState(botAI ? botAI->GetBot() : nullptr);
    if (!state)
        return false;

    return state->phase == AlgalonPhase::One && state->introEndMs &&
           getMSTimeDiff(state->introEndMs, getMSTime()) <= ULDUAR_ALGALON_OPENER_MS;
}

Player* GetAlgalonOpenerTank(PlayerbotAI* botAI)
{
    Player* holder = GetAlgalonBossTank(botAI);
    return holder && IsAlgalonSwapTank(holder) ? holder : nullptr;
}

char const* AlgalonThreatRedirectSpell(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_HUNTER:
            return "misdirection";
        case CLASS_ROGUE:
            return "tricks of the trade";
        default:
            return nullptr;
    }
}

Player* GetAlgalonPickupTank(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!state || !group)
        return nullptr;

    auto rank = [](Player* tank)
    {
        uint8 const stacks = GetAlgalonPhasePunchStacks(tank);
        return std::make_tuple(stacks >= ULDUAR_ALGALON_PHASE_PUNCH_SWAP_STACKS ? 1 : 0, IsBot(tank) ? 0 : 1, stacks,
                               tank->GetGUID());
    };

    Player* best = nullptr;
    for (ObjectGuid const& guid : state->swapPair)
    {
        Player* tank = FindGroupMember(group, guid);
        if (CanStayOut(tank) && (!best || rank(tank) < rank(best)))
            best = tank;
    }

    return best;
}

bool AlgalonShouldPickUp(Player* bot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    if (!botAI || IsAlgalonPhased(bot) || !IsAlgalonSwapTank(bot) || !AlgalonEngaged(botAI))
        return false;

    Unit* boss = GetAlgalon(botAI);
    if (!boss || boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
        return false;

    Unit* victim = boss->GetVictim();
    Player* holder = victim ? victim->ToPlayer() : nullptr;

    if (AlgalonBigBangLatched(bot))
        return GetAlgalonBigBangSoaker(botAI) == bot && holder != bot;

    if (holder && IsAlgalonSwapTank(holder) && !IsAlgalonPhased(holder))
        return false;

    return GetAlgalonPickupTank(botAI) == bot;
}

bool AlgalonShouldSwap(Player* bot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    if (!botAI || !state || IsAlgalonPhased(bot) || !IsAlgalonSwapTank(bot) || !AlgalonEngaged(botAI))
        return false;

    Player* holder = GetAlgalonBossTank(botAI);
    if (!holder || holder == bot || !IsAlgalonSwapTank(holder))
        return false;

    if (AlgalonBigBangCasting(botAI))
        return false;

    return IsAlgalonPhased(holder) || SwapDue(*state, holder, bot, getMSTime());
}

bool AlgalonTakesBossNow(Player* bot) { return AlgalonShouldPickUp(bot) || AlgalonShouldSwap(bot); }

bool AlgalonYieldsBoss(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || (!state->swapPair.count(bot->GetGUID()) && state->handler != bot->GetGUID()))
        return false;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI)
        return false;

    Player* holder = GetAlgalonBossTank(botAI);
    if (!holder || holder == bot || !IsAlgalonSwapTank(holder) || IsAlgalonPhased(holder))
        return false;

    return !AlgalonShouldPickUp(bot) && !AlgalonShouldSwap(bot);
}

Player* AlgalonLoneHolder(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    Player* holder = GetAlgalonBossTank(botAI);
    if (!state || !holder || !IsAlgalonSwapTank(holder) || !CanStayOut(holder))
        return nullptr;

    for (ObjectGuid const& guid : state->swapPair)
    {
        Player* partner = FindGroupMember(bot->GetGroup(), guid);
        if (partner && partner != holder && CanStayOut(partner))
            return nullptr;
    }

    return holder;
}

bool AlgalonOffTankWorking(Player* bot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    if (!botAI || !IsAlgalonSwapTank(bot))
        return false;

    Player* holder = GetAlgalonBossTank(botAI);
    if (!holder || holder == bot || !IsAlgalonSwapTank(holder))
        return false;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    return target && target != GetAlgalon(botAI);
}

bool IsAlgalonThreatRedirectDue(PlayerbotAI* botAI, Player* bot)
{
    char const* spell = AlgalonThreatRedirectSpell(bot);
    if (!spell || IsAlgalonPhased(bot) || !AlgalonInOpener(botAI))
        return false;

    Player* tank = GetAlgalonOpenerTank(botAI);
    if (!tank || tank == bot)
        return false;

    float const range =
        bot->getClass() == CLASS_ROGUE ? ULDUAR_ALGALON_TRICKS_RANGE : ULDUAR_ALGALON_MISDIRECTION_RANGE;
    return bot->GetExactDist(tank) <= range && botAI->CanCastSpell(spell, tank);
}

bool IsAlgalonTankPickupDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (AlgalonShouldPickUp(bot))
        return true;

    Unit* boss = GetAlgalon(botAI);
    return boss && !boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) && boss->GetVictim() == bot &&
           IsAlgalonSwapTank(bot) && !IsAlgalonPhased(bot) && AlgalonEngaged(botAI) &&
           AI_VALUE(Unit*, "current target") != boss;
}

bool IsAlgalonYieldBossDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* boss = GetAlgalon(botAI);
    return boss && AlgalonYieldsBoss(bot) && (bot->GetVictim() == boss || AI_VALUE(Unit*, "current target") == boss);
}
}
