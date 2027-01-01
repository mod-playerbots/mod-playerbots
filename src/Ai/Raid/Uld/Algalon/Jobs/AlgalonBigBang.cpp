/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonBigBang.h"
#include "AlgalonHide.h"
#include "AlgalonTanks.h"
#include "Creature.h"
#include "LastMovementValue.h"
#include "Playerbots.h"
#include "RaidHumanTankCall.h"
#include "RaidTankDefensive.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "Timer.h"
#include "UldTankCall.h"
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <tuple>

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
bool CanDisperse(Player* member)
{
    return member->HasSpell(SPELL_ALGALON_DISPERSION) &&
           !member->GetSpellHistory()->HasCooldown(SPELL_ALGALON_DISPERSION);
}

Player* ElectBackup(Group* group, Player* soaker)
{
    return Lowest(Unphased(group), [soaker](Player* member)
                  { return member != soaker && IsBot(member) && CanDisperse(member); }, ByGuid);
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
    LastMovement& last = Booking(tank);
    if (!last.msTime || std::none_of(state.holes.begin(), state.holes.end(), [&last](AlgalonScanUnit const& hole)
                                     { return hole.position.GetExactDist2d(last.lastMoveShort) <=
                                              ULDUAR_ALGALON_SHELTER_RADIUS; }))
        return;

    tank->StopMoving();
    last.clear();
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
    return Lowest(Unphased(group), IsBot, [](Player* member)
                  { return std::make_tuple(!PlayerbotAI::IsTank(member), PlayerbotAI::IsHeal(member),
                                           ~member->GetHealth()); });
}

struct ClassSpells
{
    uint8 playerClass;
    std::array<char const*, 3> spells;
};

constexpr std::array<ClassSpells, 4> SOAKER_PREP = {{
    {CLASS_PRIEST, {"power word: shield", "renew"}},
    {CLASS_DRUID, {"rejuvenation", "lifebloom"}},
    {CLASS_SHAMAN, {"riptide", "earth shield"}},
    {CLASS_PALADIN, {"sacred shield"}},
}};

constexpr std::array<ClassSpells, 4> SOAKER_RESCUE = {{
    {CLASS_PALADIN, {"lay on hands", "holy shock", "flash of light"}},
    {CLASS_SHAMAN, {"riptide", "lesser healing wave"}},
    {CLASS_DRUID, {"swiftmend", "nourish"}},
    {CLASS_PRIEST, {"penance", "power word: shield", "flash heal"}},
}};

char const* FirstCastable(Player* bot, Player* soaker, std::array<ClassSpells, 4> const& table, bool layers)
{
    if (!soaker)
        return nullptr;

    PlayerbotAI* botAI = AiOf(bot);
    auto const wasted = [&](std::string_view spell)
    {
        return (spell == "power word: shield" && soaker->HasAura(SPELL_ALGALON_WEAKENED_SOUL)) ||
               (spell == "earth shield" && botAI->HasAura("earth shield", soaker)) ||
               (spell == "lay on hands" && soaker->GetHealthPct() >= ULDUAR_ALGALON_RESCUE_LAY_ON_HANDS_PCT);
    };
    for (ClassSpells const& row : table)
        for (char const* spell : row.spells)
            if (row.playerClass == bot->getClass() && spell && !wasted(spell) &&
                !(layers && botAI->HasAura(spell, soaker, false, true)) && botAI->CanCastSpell(spell, soaker))
                return spell;

    return nullptr;
}

char const* SoakerExternal(Player* bot, Player* soaker)
{
    constexpr std::pair<uint32, char const*> externals[] = {
        {SPELL_ALGALON_PAIN_SUPPRESSION, "pain suppression"},
        {SPELL_ALGALON_GUARDIAN_SPIRIT, "guardian spirit"},
        {SPELL_ALGALON_HAND_OF_SACRIFICE, "hand of sacrifice"},
    };
    for (auto const& [auraId, spell] : externals)
        if (soaker && !soaker->HasAura(auraId) && AiOf(bot)->CanCastSpell(spell, soaker))
            return spell;

    return nullptr;
}

Player* RescueTarget(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    if (!state || !state->lastBigBangEndMs ||
        getMSTimeDiff(state->lastBigBangEndMs, getMSTime()) > ULDUAR_ALGALON_RESCUE_WINDOW_MS)
        return nullptr;

    Player* soaker = FindGroupMember(bot->GetGroup(), state->lastSoaker);
    return CanStayOut(soaker) && soaker->GetHealthPct() < ULDUAR_ALGALON_RESCUE_HP_PCT ? soaker : nullptr;
}

bool TankCaughtOut(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && (state->swapPair.count(bot->GetGUID()) || state->handler == bot->GetGUID()) &&
           GetAlgalonHideRole(bot) == AlgalonHideRole::NoShelter;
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
    auto const able = [&](Player* member)
    {
        return member != except && IsBot(member) && member->HasSpell(SPELL_ALGALON_DISPERSION) &&
               static_cast<int64>(member->GetSpellHistory()->GetRemainingCooldown(SPELL_ALGALON_DISPERSION)) <=
                   castByMs;
    };
    return Lowest(Unphased(group), able, ByGuid);
}

void ElectBigBangSoakers(Player* bot, Creature* boss, AlgalonEncounterState& state)
{
    Group* group = bot->GetGroup();
    Spell* cast = CurrentBigBang(boss);
    int32 const remaining =
        cast ? static_cast<int32>(cast->GetCastTimeRemaining()) : ULDUAR_ALGALON_BIG_BANG_CAST_MS;
    int32 const castBy = remaining - ULDUAR_ALGALON_SOAK_DISPERSION_MS;
    if (Player* disperser = ElectDisperser(group, castBy, nullptr))
    {
        state.bigBangSoaker = disperser->GetGUID();
        state.bigBangBackup = GuidOf(ElectDisperser(group, castBy, disperser));
        return;
    }

    Player* holder = BossHolder(boss);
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

    if (!soaker)
        soaker = GetAlgalonPickupTank(bot);

    if (!soaker && CanStayOut(holder))
        soaker = holder;

    state.bigBangSoaker = GuidOf(soaker);
    state.bigBangBackup = GuidOf(ElectBackup(group, soaker));
}

void KeepBigBangSoaker(Group* group, AlgalonEncounterState& state)
{
    Player* soaker = FindGroupMember(group, state.bigBangSoaker);
    Player* backup = FindGroupMember(group, state.bigBangBackup);
    if (!CanStayOut(soaker))
    {
        bool const priestLost =
            soaker ? soaker->HasSpell(SPELL_ALGALON_DISPERSION) : !state.disperser.IsEmpty();
        Player* next = priestLost && CanStayOut(backup)
                           ? nullptr
                           : SoakingPartner(group, state, soaker, ULDUAR_ALGALON_PHASE_PUNCH_SWAP_STACKS - 1);
        bool const byBackup = !next && CanStayOut(backup);
        if (!next)
            next = byBackup ? backup : LastOneOut(group);

        if (next)
        {
            soaker = next;
            state.bigBangSoaker = next->GetGUID();
            if (byBackup)
                backup = nullptr;
            else
                StopRunIntoHole(next, state);
        }
    }

    if (!CanStayOut(backup))
        state.bigBangBackup = GuidOf(ElectBackup(group, soaker));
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

bool AlgalonDispersionSoak(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    return state && !state->disperser.IsEmpty();
}

Player* GetAlgalonBigBangSoaker(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state ? FindGroupMember(bot->GetGroup(), state->bigBangSoaker) : nullptr;
}

bool AlgalonStaysOut(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state &&
           (state->bigBangSoaker == bot->GetGUID() || state->bigBangBackup == bot->GetGUID());
}

bool IsAlgalonBigBangSoakDue(Player* bot)
{
    if (IsAlgalonPhased(bot) || !AlgalonBigBangLatched(bot) || (!AlgalonStaysOut(bot) && !TankCaughtOut(bot)))
        return false;

    int32 const remaining = AlgalonBigBangRemainingMs(bot);
    if (remaining < 0)
        return false;

    if (CanDisperse(bot))
        return remaining <= ULDUAR_ALGALON_SOAK_DISPERSION_MS;

    return remaining <= ULDUAR_ALGALON_SOAK_DEFENSIVE_MS &&
           NextTankDefensive(AiOf(bot), bot, true) != 0;
}

bool SoakBigBang(Player* bot)
{
    if (CanDisperse(bot))
    {
        if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
            bot->InterruptSpell(CURRENT_CHANNELED_SPELL);

        return CastOn(bot, "dispersion", bot);
    }

    uint32 const defensive = NextTankDefensive(AiOf(bot), bot, true);
    return defensive && AiOf(bot)->CastSpell(defensive, bot);
}

bool IsAlgalonBigBangExternalDue(Player* bot)
{
    uint8 const playerClass = bot->getClass();
    if ((playerClass != CLASS_PRIEST && playerClass != CLASS_PALADIN) || IsAlgalonPhased(bot) ||
        !AlgalonBigBangLatched(bot) || AlgalonBigBangRemainingMs(bot) < ULDUAR_ALGALON_EXTERNAL_MIN_REMAINING_MS)
        return false;

    Player* soaker = GetAlgalonBigBangSoaker(bot);
    return soaker && !AlgalonStaysOut(bot) && !soaker->HasSpell(SPELL_ALGALON_DISPERSION) &&
           SoakerExternal(bot, soaker);
}

bool CastSoakerExternal(Player* bot)
{
    Player* soaker = GetAlgalonBigBangSoaker(bot);
    return CastOn(bot, SoakerExternal(bot, soaker), soaker);
}

bool IsAlgalonSoakerPrepDue(Player* bot)
{
    if (!AlgalonBigBangLatched(bot) || IsAlgalonPhased(bot) || !PlayerbotAI::IsHeal(bot) ||
        AlgalonHideSlackMs(bot) <= ULDUAR_ALGALON_PREP_GCD_MS)
        return false;

    Player* soaker = GetAlgalonBigBangSoaker(bot);
    return soaker && soaker != bot && !IsAlgalonPhased(soaker) && !soaker->HasSpell(SPELL_ALGALON_DISPERSION) &&
           FirstCastable(bot, soaker, SOAKER_PREP, true);
}

bool CastSoakerPrep(Player* bot)
{
    Player* soaker = GetAlgalonBigBangSoaker(bot);
    return CastOn(bot, FirstCastable(bot, soaker, SOAKER_PREP, true), soaker);
}

bool IsAlgalonSoakerRescueDue(Player* bot)
{
    Player* soaker = RescueTarget(bot);
    return soaker && soaker != bot && !IsAlgalonPhased(bot) && !AlgalonHoleNear(bot, ULDUAR_ALGALON_SHELTER_RADIUS) &&
           PlayerbotAI::IsHeal(bot) && FirstCastable(bot, soaker, SOAKER_RESCUE, false);
}

bool CastSoakerRescue(Player* bot)
{
    Player* soaker = RescueTarget(bot);
    return CastOn(bot, FirstCastable(bot, soaker, SOAKER_RESCUE, false), soaker);
}
}
