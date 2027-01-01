/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonTanks.h"
#include "AlgalonBerserk.h"
#include "AlgalonBigBang.h"
#include "AlgalonDodge.h"
#include "Creature.h"
#include "LastMovementValue.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "Timer.h"
#include <algorithm>
#include <tuple>

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
bool DefensiveHandoverDue(AlgalonEncounterState const& state, Player* holder, Player* taker, uint32 now)
{
    if (!state.disperser.IsEmpty() || !IsBot(holder) || !IsBot(taker) ||
        GetAlgalonPhasePunchStacks(taker) > ULDUAR_ALGALON_HANDOVER_PARTNER_STACKS ||
        !BigBangDueWithin(state, ULDUAR_ALGALON_EARLY_SWAP_SECONDS, now))
        return false;

    int32 const untilNeeded =
        MsUntil(state.nextBigBangMs, now) + ULDUAR_ALGALON_BIG_BANG_CAST_MS - ULDUAR_ALGALON_SOAK_DEFENSIVE_MS;
    uint32 const within = static_cast<uint32>(std::max(0, untilNeeded));
    return !ReadyTankDefensive(holder, true, within) && ReadyTankDefensive(taker, true, within);
}

bool CalledLately(AlgalonEncounterState const& state, uint32 now)
{
    return state.lastTankCallMs && getMSTimeDiff(state.lastTankCallMs, now) < ULDUAR_ALGALON_TANK_CALL_MS;
}

bool SwapNeedsCall(AlgalonEncounterState const& state, Player* holder, Player* partner, uint32 now)
{
    return partner && !IsBot(partner) && CanStayOut(partner) && SwapDue(state, holder, partner, now);
}

char const* RedirectSpell(Player* bot)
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

bool CastBackupTaunt(Player* bot, Creature* boss)
{
    if (bot->getClass() != CLASS_PALADIN)
        return bot->IsWithinDistInMap(boss, ULDUAR_ALGALON_AREA_TAUNT_RANGE) && CastAreaShout(AiOf(bot));

    Unit* victim = boss->GetVictim();
    return victim && victim != bot && victim->IsPlayer() && AiOf(bot)->CanCastSpell("righteous defense", victim) &&
           CastOn(bot, "righteous defense", victim);
}

bool ShouldPickUp(Player* bot)
{
    Creature* boss = !IsAlgalonPhased(bot) && IsAlgalonSwapTank(bot) ? EngagedAlgalon(bot) : nullptr;
    if (!boss || !Selectable(boss))
        return false;

    Player* holder = BossHolder(boss);
    if (AlgalonBigBangLatched(bot))
        return GetAlgalonBigBangSoaker(bot) == bot && holder != bot;

    return !(holder && IsAlgalonSwapTank(holder) && !IsAlgalonPhased(holder)) && GetAlgalonPickupTank(bot) == bot;
}
}

std::vector<Player*> OrderedTanks(Player* bot)
{
    std::vector<Player*> tanks;
    for (Player* tank : {GetGroupMainTank(bot), GetGroupAssistTank(bot, 0), GetGroupAssistTank(bot, 1),
                         GetGroupAssistTank(bot, 2)})
        if (tank && std::find(tanks.begin(), tanks.end(), tank) == tanks.end())
            tanks.push_back(tank);

    return tanks;
}

void EnsureSwapPair(Player* bot, Creature* boss, AlgalonEncounterState& state, std::vector<Player*> const& tanks)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    bool const fighting = boss->IsInCombat();
    std::vector<Player*> candidates = tanks;
    std::stable_partition(candidates.begin(), candidates.end(), IsBot);
    if (!fighting)
    {
        if (std::count_if(tanks.begin(), tanks.end(), IsBot) < 2)
            candidates = tanks;

        candidates.resize(std::min<size_t>(candidates.size(), 2));
    }

    DropFrom(state.swapPair,
             [&](ObjectGuid const& guid)
             {
                 Player* tank = FindGroupMember(group, guid);
                 return fighting ? !InFight(tank)
                                 : std::find(candidates.begin(), candidates.end(), tank) == candidates.end();
             });

    for (Player* tank : candidates)
        if (state.swapPair.size() < 2 && InFight(tank))
            state.swapPair.insert(tank->GetGUID());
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

void CallHumanTank(Player* bot, Creature* boss, AlgalonEncounterState& state, uint32 now)
{
    if (state.bigBangCasting || state.tauntsHeld || CalledLately(state, now))
        return;

    Group* group = bot->GetGroup();
    Player* holder = BossHolder(boss);
    if (!holder || !state.swapPair.count(holder->GetGUID()))
    {
        Player* pickup = GetAlgalonPickupTank(bot);
        Player* sender = FindTracker(group);
        if (!pickup || IsBot(pickup) || !sender)
            return;

        std::string const on = holder ? " he is on " + holder->GetName() : " he is loose";
        SendAlgalonCall(sender, pickup->GetName() + ", taunt Algalon now:" + on);
        state.lastTankCallMs = now;
        return;
    }

    Player* partner = PairPartner(group, state, holder);
    if (!IsBot(holder) || !CanStayOut(holder) || !SwapNeedsCall(state, holder, partner, now))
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
    if (state.unreachable.IsEmpty())
        state.unreachableSinceMs = now;

    state.unreachable = boss->GetCannotReachTarget();
    Player* holder = BossHolder(boss);
    Player* sender = FindTracker(group);
    if (!HolderStepsOut(state, now) || !sender || !holder || IsBot(holder) ||
        !state.swapPair.count(holder->GetGUID()) || CalledLately(state, now))
        return;

    SendAlgalonCall(sender, holder->GetName() + ", step away from Algalon until he follows: he is evading");
    state.lastTankCallMs = now;
}

Player* GetAlgalonPickupTank(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return nullptr;

    auto const rank = [](Player* tank)
    {
        uint8 const stacks = GetAlgalonPhasePunchStacks(tank);
        return std::make_tuple(stacks >= ULDUAR_ALGALON_PHASE_PUNCH_SWAP_STACKS, !IsBot(tank), stacks,
                               tank->GetGUID());
    };
    return Lowest(PairTanks(bot->GetGroup(), *state), CanStayOut, rank);
}

bool AlgalonShouldSwap(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    Creature* boss =
        state && !IsAlgalonPhased(bot) && IsAlgalonSwapTank(bot) ? EngagedAlgalon(bot) : nullptr;
    Player* holder = BossHolder(boss);
    return holder && holder != bot && IsAlgalonSwapTank(holder) && !CurrentBigBang(boss) &&
           (IsAlgalonPhased(holder) || SwapDue(*state, holder, bot, getMSTime()));
}

bool AlgalonTakesBossNow(Player* bot) { return ShouldPickUp(bot) || AlgalonShouldSwap(bot); }

bool AlgalonYieldsBoss(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || (!state->swapPair.count(bot->GetGUID()) && state->handler != bot->GetGUID()))
        return false;

    Player* holder = GetAlgalonBossTank(bot);
    return holder && holder != bot && IsAlgalonSwapTank(holder) && !IsAlgalonPhased(holder) &&
           !AlgalonTakesBossNow(bot);
}

Player* AlgalonLoneHolder(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    Player* holder = GetAlgalonBossTank(bot);
    if (!state || !holder || !IsAlgalonSwapTank(holder) || !CanStayOut(holder))
        return nullptr;

    for (Player* partner : PairTanks(bot->GetGroup(), *state))
        if (partner != holder && CanStayOut(partner))
            return nullptr;

    return holder;
}

bool AlgalonOffTankWorking(Player* bot)
{
    if (!IsAlgalonSwapTank(bot))
        return false;

    Player* holder = GetAlgalonBossTank(bot);
    if (!holder || holder == bot || !IsAlgalonSwapTank(holder))
        return false;

    Unit* target = CurrentTargetOf(bot);
    return target && target != FindAlgalon(bot);
}

bool IsAlgalonThreatRedirectDue(Player* bot)
{
    char const* spell = RedirectSpell(bot);
    AlgalonEncounterState const* state = spell && !IsAlgalonPhased(bot) ? FindState(bot) : nullptr;
    if (!state || state->phase != AlgalonPhase::One || !state->introEndMs ||
        getMSTimeDiff(state->introEndMs, getMSTime()) > ULDUAR_ALGALON_OPENER_MS)
        return false;

    Player* tank = RedirectTank(bot);
    float const range =
        bot->getClass() == CLASS_ROGUE ? ULDUAR_ALGALON_TRICKS_RANGE : ULDUAR_ALGALON_MISDIRECTION_RANGE;
    return tank && tank != bot && bot->GetExactDist(tank) <= range && AiOf(bot)->CanCastSpell(spell, tank);
}

Player* RedirectTank(Player* bot)
{
    Player* holder = GetAlgalonBossTank(bot);
    return holder && IsAlgalonSwapTank(holder) ? holder : nullptr;
}

Unit* RedirectBoss(Player* bot)
{
    Creature* boss = FindAlgalon(bot);
    return boss && Selectable(boss) ? boss : nullptr;
}

bool IsAlgalonTankPickupDue(Player* bot)
{
    if (ShouldPickUp(bot))
        return true;

    Creature* boss = IsAlgalonSwapTank(bot) && !IsAlgalonPhased(bot) ? EngagedAlgalon(bot) : nullptr;
    return boss && Selectable(boss) && boss->GetVictim() == bot && CurrentTargetOf(bot) != boss;
}

bool TakeBoss(RaidTankAction& self, Player* bot)
{
    Creature* boss = FindAlgalon(bot);
    if (!boss)
        return false;

    bool const soaking = AlgalonBigBangLatched(bot) && GetAlgalonBigBangSoaker(bot) == bot;
    LastMovement& last = Booking(bot);
    if (soaking && last.msTime && AlgalonWalkEntersField(bot, last.lastMoveShort, ULDUAR_ALGALON_SHELTER_RADIUS))
    {
        bot->StopMoving();
        last.clear();
    }

    Player* holder = BossHolder(boss);
    bool const backup = !holder || !IsAlgalonSwapTank(holder) || soaking;
    if (boss->GetVictim() != bot && !AlgalonTauntsHeld(bot) &&
        (CastClassTaunt(AiOf(bot), boss) || (backup && CastBackupTaunt(bot, boss))))
    {
        // Attack before clearing the booking: it stops a walk booked below combat, and a dodge under way is forced.
        self.Attack(boss);
        last.clear();
        return true;
    }

    return CurrentTargetOf(bot) != boss && self.Attack(boss);
}

bool IsAlgalonYieldBossDue(Player* bot)
{
    Creature* boss = FindAlgalon(bot);
    return boss && AlgalonYieldsBoss(bot) && (bot->GetVictim() == boss || CurrentTargetOf(bot) == boss);
}

bool YieldBoss(Player* bot)
{
    Creature* boss = FindAlgalon(bot);
    if (!boss)
        return false;

    if (bot->GetVictim() == boss)
        bot->AttackStop();

    if (CurrentTargetOf(bot) == boss)
        AiOf(bot)->GetAiObjectContext()->GetValue<Unit*>("current target")->Set(nullptr);

    return true;
}
}
