/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonBigBang.h"

#include <string>
#include <tuple>
#include <vector>

#include "AiObjectContext.h"
#include "AlgalonHide.h"
#include "AlgalonTanks.h"
#include "Creature.h"
#include "Group.h"
#include "LastMovementValue.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidHumanTankCall.h"
#include "RaidTankDefensive.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "Timer.h"
#include "UldTankCall.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
Player* ElectBackup(Group* group, Player* soaker)
{
    Player* best = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member == soaker || !CanStayOut(member) || !GET_PLAYERBOT_AI(member) || !AlgalonCanDisperse(member))
            continue;

        if (!best || member->GetGUID() < best->GetGUID())
            best = member;
    }

    return best;
}

bool SoakCovered(Player* tank, uint32 hitMs)
{
    uint32 const castBy = hitMs > static_cast<uint32>(ULDUAR_ALGALON_SOAK_DEFENSIVE_MS)
                              ? hitMs - static_cast<uint32>(ULDUAR_ALGALON_SOAK_DEFENSIVE_MS)
                              : 0;
    return ReadyTankDefensive(tank, true, castBy) || RunningTankDefensive(tank, true, hitMs);
}

void StopRunIntoHole(Player* tank, AlgalonEncounterState const& state)
{
    PlayerbotAI* tankAI = GET_PLAYERBOT_AI(tank);
    if (!tankAI)
        return;

    LastMovement& last = tankAI->GetAiObjectContext()->GetValue<LastMovement&>("last movement")->Get();
    if (!last.msTime)
        return;

    for (AlgalonScanUnit const& hole : state.holes)
    {
        if (hole.position.GetExactDist2d(last.lastMoveShort.GetPositionX(), last.lastMoveShort.GetPositionY()) <= ULDUAR_ALGALON_SHELTER_RADIUS)
        {
            tank->StopMoving();
            last.clear();
            return;
        }
    }
}

Player* SoakingPartner(Group* group, AlgalonEncounterState const& state, Player* tank, uint8 maxStacks)
{
    for (ObjectGuid const& guid : state.swapPair)
    {
        Player* partner = FindGroupMember(group, guid);
        if (partner && partner != tank && IsBot(partner) && CanStayOut(partner) &&
            GetAlgalonPhasePunchStacks(partner) <= maxStacks)
            return partner;
    }

    return nullptr;
}

Player* LastOneOut(Group* group)
{
    auto const rank = [](Player* member)
    { return std::make_tuple(PlayerbotAI::IsTank(member), !PlayerbotAI::IsHeal(member), member->GetHealth()); };

    Player* best = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (IsBot(member) && CanStayOut(member) && (!best || rank(member) > rank(best)))
            best = member;
    }

    return best;
}
}

void CallBigBang(Group* group, Creature* boss, AlgalonEncounterState& state, bool castStarted)
{
    Player* tracker = FindTracker(group);
    if (!tracker)
        return;

    Player* soaker = FindGroupMember(group, state.bigBangSoaker);
    if (castStarted)
    {
        state.bigBangHideCalled = false;
        char const* const kit =
            soaker && soaker->HasSpell(SPELL_ALGALON_DISPERSION) ? " with Dispersion" : " with a defensive";
        std::string stays =
            soaker ? soaker->GetName() + " stays out" + kit + ". Everyone else" : std::string("Everyone");
        Player* holder = BossHolder(boss);
        if (soaker && holder && holder != soaker && !IsBot(holder) && state.swapPair.count(holder->GetGUID()))
            stays = holder->GetName() + ", hide too: " + soaker->GetName() + " takes it. Everyone else";

        SendAlgalonCall(tracker, "Big Bang in 8 s: " + stays + ", get next to a black hole");
        return;
    }

    Spell* cast = CurrentBigBang(boss);
    if (state.bigBangHideCalled || !cast || cast->GetCastTimeRemaining() > ULDUAR_ALGALON_HIDE_CALL_MS)
        return;

    state.bigBangHideCalled = true;
    std::string const who = soaker ? "everyone but " + soaker->GetName() + " into" : std::string("into");
    SendAlgalonCall(tracker, "Big Bang: " + who + " a black hole NOW and stay in it until it lands");
}

Player* ElectDisperser(Group* group, int32 castByMs, Player* except)
{
    Player* best = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member == except || !CanStayOut(member) || !IsBot(member) || !member->HasSpell(SPELL_ALGALON_DISPERSION) ||
            static_cast<int64>(member->GetSpellHistory()->GetRemainingCooldown(SPELL_ALGALON_DISPERSION)) > castByMs)
            continue;

        if (!best || member->GetGUID() < best->GetGUID())
            best = member;
    }

    return best;
}

void ElectBigBangSoakers(Player* bot, Creature* boss, AlgalonEncounterState& state)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    Spell* cast = CurrentBigBang(boss);
    int32 const remaining =
        cast ? static_cast<int32>(cast->GetCastTimeRemaining()) : static_cast<int32>(ULDUAR_ALGALON_BIG_BANG_CAST_MS);
    int32 const castBy = remaining - ULDUAR_ALGALON_SOAK_DISPERSION_MS;
    if (Player* disperser = ElectDisperser(group, castBy, nullptr))
    {
        Player* backup = ElectDisperser(group, castBy, disperser);
        state.bigBangSoaker = disperser->GetGUID();
        state.bigBangBackup = backup ? backup->GetGUID() : ObjectGuid::Empty;
        return;
    }

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    Unit* victim = boss->GetVictim();
    Player* holder = victim ? victim->ToPlayer() : nullptr;

    Player* soaker = nullptr;
    if (CanStayOut(holder) && IsAlgalonSwapTank(holder))
    {
        soaker = holder;
        if (!IsBot(holder) && !SoakCovered(holder, ULDUAR_ALGALON_BIG_BANG_CAST_MS))
        {
            Player* partner = SoakingPartner(group, state, holder, ULDUAR_ALGALON_HANDOVER_PARTNER_STACKS);
            if (partner && SoakCovered(partner, ULDUAR_ALGALON_BIG_BANG_CAST_MS))
                soaker = partner;
        }
    }

    if (!soaker && botAI)
        soaker = GetAlgalonPickupTank(botAI);

    if (!soaker && CanStayOut(holder))
        soaker = holder;

    Player* backup = ElectBackup(group, soaker);
    state.bigBangSoaker = soaker ? soaker->GetGUID() : ObjectGuid::Empty;
    state.bigBangBackup = backup ? backup->GetGUID() : ObjectGuid::Empty;
}

void KeepBigBangSoaker(Player* bot, AlgalonEncounterState& state)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    Player* soaker = FindGroupMember(group, state.bigBangSoaker);
    Player* backup = FindGroupMember(group, state.bigBangBackup);
    if (!CanStayOut(soaker))
    {
        bool const priestLost =
            soaker ? soaker->HasSpell(SPELL_ALGALON_DISPERSION) : !state.disperser.IsEmpty();
        bool const backupFirst = priestLost && CanStayOut(backup);
        if (Player* partner = backupFirst ? nullptr
                                          : SoakingPartner(group, state, soaker,
                                                           ULDUAR_ALGALON_PHASE_PUNCH_SWAP_STACKS - 1))
        {
            soaker = partner;
            state.bigBangSoaker = soaker->GetGUID();
            StopRunIntoHole(partner, state);
        }
        else if (CanStayOut(backup))
        {
            soaker = backup;
            backup = nullptr;
            state.bigBangSoaker = soaker->GetGUID();
        }
        else if (Player* last = LastOneOut(group))
        {
            soaker = last;
            state.bigBangSoaker = soaker->GetGUID();
            StopRunIntoHole(last, state);
        }
    }

    if (!CanStayOut(backup))
    {
        backup = ElectBackup(group, soaker);
        state.bigBangBackup = backup ? backup->GetGUID() : ObjectGuid::Empty;
    }
}

void CallHumanSoak(Group* group, Creature* boss, AlgalonEncounterState& state)
{
    Player* soaker = FindGroupMember(group, state.bigBangSoaker);
    Spell* cast = CurrentBigBang(boss);
    if (state.humanSoakCalled || !soaker || IsBot(soaker) || !CanStayOut(soaker) || !cast)
        return;

    int32 const remaining = cast->GetCastTimeRemaining();
    Player* sender = FindTracker(group);
    if (remaining < 0 || remaining > ULDUAR_ALGALON_HUMAN_SOAK_CALL_MS || !sender)
        return;

    state.humanSoakCalled = true;
    uint32 const hitInMs = static_cast<uint32>(remaining);
    CallHumanTankDefensive(sender, soaker, ReadyTankDefensiveSpell(soaker, true, 0, hitInMs), hitInMs,
                           UldTankCallReason("uld_tank_call_big_bang", "Big Bang hits you"), 0);
}

Player* GetAlgalonRescueTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !state->engaged || !state->lastBigBangEndMs ||
        getMSTimeDiff(state->lastBigBangEndMs, getMSTime()) > ULDUAR_ALGALON_RESCUE_WINDOW_MS)
        return nullptr;

    Player* soaker = FindGroupMember(bot->GetGroup(), state->lastSoaker);
    return CanStayOut(soaker) && soaker->GetHealthPct() < ULDUAR_ALGALON_RESCUE_HP_PCT ? soaker : nullptr;
}

char const* GetAlgalonSoakerExternal(PlayerbotAI* botAI, Player* soaker)
{
    if (!botAI || !soaker)
        return nullptr;

    if (!soaker->HasAura(SPELL_ALGALON_PAIN_SUPPRESSION) && botAI->CanCastSpell("pain suppression", soaker))
        return "pain suppression";

    if (!soaker->HasAura(SPELL_ALGALON_GUARDIAN_SPIRIT) && botAI->CanCastSpell("guardian spirit", soaker))
        return "guardian spirit";

    if (!soaker->HasAura(SPELL_ALGALON_HAND_OF_SACRIFICE) && botAI->CanCastSpell("hand of sacrifice", soaker))
        return "hand of sacrifice";

    return nullptr;
}

char const* GetAlgalonSoakerPrep(PlayerbotAI* botAI, Player* soaker)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !soaker)
        return nullptr;

    std::vector<char const*> layers;
    switch (bot->getClass())
    {
        case CLASS_PRIEST:
            if (!soaker->HasAura(SPELL_ALGALON_WEAKENED_SOUL))
                layers.push_back("power word: shield");
            layers.push_back("renew");
            break;
        case CLASS_DRUID:
            layers = {"rejuvenation", "lifebloom"};
            break;
        case CLASS_SHAMAN:
            layers.push_back("riptide");
            if (!botAI->HasAura("earth shield", soaker))
                layers.push_back("earth shield");
            break;
        case CLASS_PALADIN:
            layers.push_back("sacred shield");
            break;
        default:
            break;
    }

    for (char const* layer : layers)
        if (!botAI->HasAura(layer, soaker, false, true) && botAI->CanCastSpell(layer, soaker))
            return layer;

    return nullptr;
}

char const* GetAlgalonRescueSpell(PlayerbotAI* botAI, Player* soaker)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !soaker)
        return nullptr;

    std::vector<char const*> heals;
    switch (bot->getClass())
    {
        case CLASS_PALADIN:
            if (soaker->GetHealthPct() < ULDUAR_ALGALON_RESCUE_LAY_ON_HANDS_PCT)
                heals.push_back("lay on hands");
            heals.push_back("holy shock");
            heals.push_back("flash of light");
            break;
        case CLASS_SHAMAN:
            heals = {"riptide", "lesser healing wave"};
            break;
        case CLASS_DRUID:
            heals = {"swiftmend", "nourish"};
            break;
        case CLASS_PRIEST:
            heals.push_back("penance");
            if (!soaker->HasAura(SPELL_ALGALON_WEAKENED_SOUL))
                heals.push_back("power word: shield");
            heals.push_back("flash heal");
            break;
        default:
            break;
    }

    for (char const* heal : heals)
        if (botAI->CanCastSpell(heal, soaker))
            return heal;

    return nullptr;
}

bool AlgalonDispersionSoak(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->engaged && !state->disperser.IsEmpty();
}

Player* GetAlgalonBigBangSoaker(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    return state ? FindGroupMember(bot->GetGroup(), state->bigBangSoaker) : nullptr;
}

Player* GetAlgalonBigBangBackup(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    return state ? FindGroupMember(bot->GetGroup(), state->bigBangBackup) : nullptr;
}

bool AlgalonStaysOut(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return false;

    ObjectGuid const guid = bot->GetGUID();
    return state->bigBangSoaker == guid || state->bigBangBackup == guid;
}

bool AlgalonTankCaughtOut(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || (!state->swapPair.count(bot->GetGUID()) && state->handler != bot->GetGUID()))
        return false;

    return GetAlgalonHideRole(bot) == AlgalonHideRole::NoShelter;
}

bool AlgalonCanDisperse(Player* bot)
{
    return bot && bot->HasSpell(SPELL_ALGALON_DISPERSION) &&
           !bot->GetSpellHistory()->HasCooldown(SPELL_ALGALON_DISPERSION);
}

bool IsAlgalonBigBangSoakDue(PlayerbotAI* botAI, Player* bot)
{
    if (IsAlgalonPhased(bot) || !AlgalonBigBangLatched(bot) || (!AlgalonStaysOut(bot) && !AlgalonTankCaughtOut(bot)))
        return false;

    int32 const remaining = AlgalonBigBangRemainingMs(botAI);
    if (remaining < 0)
        return false;

    if (AlgalonCanDisperse(bot))
        return remaining <= ULDUAR_ALGALON_SOAK_DISPERSION_MS;

    return remaining <= ULDUAR_ALGALON_SOAK_DEFENSIVE_MS &&
           NextTankDefensive(botAI, bot, true) != 0;
}

bool IsAlgalonBigBangExternalDue(PlayerbotAI* botAI, Player* bot)
{
    uint8 const playerClass = bot->getClass();
    if ((playerClass != CLASS_PRIEST && playerClass != CLASS_PALADIN) || IsAlgalonPhased(bot) ||
        !AlgalonBigBangLatched(bot))
        return false;

    if (AlgalonBigBangRemainingMs(botAI) < ULDUAR_ALGALON_EXTERNAL_MIN_REMAINING_MS)
        return false;

    Player* soaker = GetAlgalonBigBangSoaker(botAI);
    if (!soaker || soaker == bot || GetAlgalonBigBangBackup(botAI) == bot || soaker->HasSpell(SPELL_ALGALON_DISPERSION))
        return false;

    return GetAlgalonSoakerExternal(botAI, soaker) != nullptr;
}

bool IsAlgalonSoakerPrepDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AlgalonBigBangLatched(bot) || IsAlgalonPhased(bot) || !PlayerbotAI::IsHeal(bot) ||
        AlgalonHideSlackMs(bot) <= ULDUAR_ALGALON_PREP_GCD_MS)
        return false;

    Player* soaker = GetAlgalonBigBangSoaker(botAI);
    if (!soaker || soaker == bot || IsAlgalonPhased(soaker) || soaker->HasSpell(SPELL_ALGALON_DISPERSION))
        return false;

    return GetAlgalonSoakerPrep(botAI, soaker) != nullptr;
}

bool IsAlgalonSoakerRescueDue(PlayerbotAI* botAI, Player* bot)
{
    Player* soaker = GetAlgalonRescueTarget(botAI);
    if (!soaker || soaker == bot || IsAlgalonPhased(bot) || AlgalonHoleNear(bot, ULDUAR_ALGALON_SHELTER_RADIUS) ||
        !PlayerbotAI::IsHeal(bot))
        return false;

    return GetAlgalonRescueSpell(botAI, soaker) != nullptr;
}
}
