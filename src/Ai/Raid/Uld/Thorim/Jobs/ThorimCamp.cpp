/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimCamp.h"
#include "PlayerbotAI.h"
#include "Spell.h"
#include "ThorimBlizzard.h"
#include "ThorimFrostNova.h"
#include "ThorimLightning.h"
#include "ThorimSlots.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include "Timer.h"
#include <algorithm>
#include <array>
#include <vector>

namespace UldThorim
{
namespace
{
constexpr uint8 LAST_CHAIN_WAIT_ORB = 2;

std::array<Position, ULDUAR_THORIM_RANGED_SLOTS> const RANGED_SPOTS = {
    Position(2123.00f, -282.00f, 419.528f), Position(2124.50f, -270.50f, 419.729f),
    Position(2137.50f, -269.00f, 419.845f), Position(2132.50f, -257.50f, 419.845f),
    Position(2142.00f, -250.50f, 419.691f), Position(2131.50f, -245.00f, 419.612f)};

std::array<Position, 7> const THUNDER_ORB_SPOTS = {
    Position(2145.50f, -222.62f, 433.30f), Position(2164.20f, -233.47f, 433.30f),
    Position(2164.55f, -293.00f, 433.30f), Position(2105.04f, -292.56f, 433.30f),
    Position(2092.95f, -263.00f, 433.30f), Position(2104.94f, -233.44f, 433.30f),
    Position(2124.30f, -222.60f, 433.30f)};

struct ShelterSpot
{
    uint8 orbIndex;
    uint8 slot;
    Position spot;
};

std::array<ShelterSpot, 13> const SHELTER_SPOTS = {{
    {0, 4, Position(2142.00f, -255.35f, 419.771f)},
    {0, 5, Position(2113.00f, -227.35f, 420.293f)},
    {1, 3, Position(2132.00f, -276.35f, 419.755f)},
    {1, 4, Position(2130.50f, -262.85f, 419.905f)},
    {1, 5, Position(2119.50f, -226.85f, 420.146f)},
    {2, 0, Position(2116.50f, -283.35f, 419.509f)},
    {2, 1, Position(2107.50f, -283.35f, 420.104f)},
    {2, 2, Position(2114.50f, -274.35f, 419.562f)},
    {2, 3, Position(2140.00f, -241.35f, 419.502f)},
    {2, 4, Position(2130.00f, -224.00f, 420.146f)},
    {3, 0, Position(2129.50f, -278.35f, 419.702f)},
    {3, 1, Position(2126.00f, -269.85f, 419.761f)},
    {6, 5, Position(2133.50f, -246.85f, 419.652f)},
}};

std::optional<uint8> ThunderOrbIndex(Unit* orb)
{
    for (uint8 index = 0; index < THUNDER_ORB_SPOTS.size(); ++index)
        if (THUNDER_ORB_SPOTS[index].GetExactDist2d(orb) <= ULDUAR_THORIM_THUNDER_ORB_MATCH_RADIUS)
            return index;

    return std::nullopt;
}

Position const* ShelterFor(uint8 orbIndex, uint8 slot)
{
    for (ShelterSpot const& row : SHELTER_SPOTS)
        if (row.orbIndex == orbIndex && row.slot == slot)
            return &row.spot;

    return nullptr;
}

Spot SweepOutOfCone(Player* bot, Unit* boss, Unit* orb, Position const& shelter, float reach, HazardSweepCache* cache)
{
    if (reach < ULDUAR_THORIM_SWEEP_STEP)
        return std::nullopt;

    std::vector<HazardCircle> circles = ThorimBlizzardCircles(bot);
    circles.emplace_back(boss->GetPosition(), ULDUAR_THORIM_CAMP_CONE_STEP_MIN_BOSS_RANGE);

    float const coneBearing = BearingTo(*boss, *orb);
    bool const inZone = ThorimSpotUnderBlizzard(bot, *bot);
    auto const accept = [&](float x, float y)
    {
        Position const at(x, y, bot->GetPositionZ());
        return InsideArenaWalls(x, y) && boss->GetExactDist2d(x, y) <= ULDUAR_THORIM_CAMP_MAX_BOSS_RANGE &&
               !InCone(boss, coneBearing, at, ULDUAR_THORIM_CONE_STEP_MARGIN) &&
               (inZone || !ThorimWalkUnderBlizzard(bot, *bot, at));
    };

    return NearestClear(bot, circles, reach, shelter, accept, cache);
}

Spot ConeStep(Player* bot, Unit* boss, Unit* orb, Position const& shelter, uint32 setOffMs, bool shelterInCone = false,
              HazardSweepCache* cache = nullptr)
{
    float const reach = ThorimConeReach(bot, setOffMs);
    return SweepOutOfCone(bot, boss, orb, shelter,
                          shelterInCone ? reach : std::min(ULDUAR_THORIM_CAMP_CONE_STEP_RADIUS, reach), cache);
}

bool ConeStepWanted(Player* bot, Unit* boss, Unit* orb, Position const& shelter)
{
    return !bot->HasUnitState(UNIT_STATE_ROOT) && InCampCone(boss, orb, *bot) &&
           (InCampCone(boss, orb, shelter) || (bot->GetExactDist2d(shelter) > ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE &&
                                               !ThorimWalkBeatsCone(bot, shelter, getMSTime())));
}

Spot ConeStepOrExit(Player* bot, Unit* boss, Unit* orb, Position const& shelter)
{
    bool const shelterInCone = InCampCone(boss, orb, shelter);
    HazardSweepCache sweep;
    if (Spot const step = ConeStep(bot, boss, orb, shelter, getMSTime(), shelterInCone, &sweep))
        return step;

    float const reach = shelterInCone
                            ? ULDUAR_THORIM_CAMP_CONE_EXIT_RADIUS
                            : std::min(ULDUAR_THORIM_CAMP_CONE_STEP_RADIUS, bot->GetExactDist2d(shelter));
    return SweepOutOfCone(bot, boss, orb, shelter, reach, &sweep);
}

bool CampChainWait(Player* bot, Unit* boss, Unit* orb, uint8 slot, Position const& shelter, ThorimRangedShelter& held)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    bool const due = state && ThorimChainWaitDue(*state, boss);
    if (held.chainChecked)
    {
        held.chainWait = held.chainWait && due;
        return held.chainWait;
    }

    held.chainChecked = true;
    if (!due || held.orbIndex > LAST_CHAIN_WAIT_ORB)
        return false;

    Spot const walk = ConeStepWanted(bot, boss, orb, shelter) ? ConeStepOrExit(bot, boss, orb, shelter) : std::nullopt;
    Position const& target = walk ? *walk : shelter;
    if (bot->GetExactDist2d(target) <= ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE ||
        !ThorimCampWalkBridgesChain(bot, slot, target))
        return false;

    uint32 const setOffMs = ThorimChainWaitSetOff(*state, boss);
    held.chainWait = !InCampCone(boss, orb, *bot) ||
                     (!InCampCone(boss, orb, shelter) && ThorimWalkBeatsCone(bot, shelter, setOffMs)) ||
                     ConeStep(bot, boss, orb, shelter, setOffMs);
    return held.chainWait;
}

uint32 CampSetOffMs(ThorimEncounterState const& state, Player* member, Unit* boss, Unit* orb)
{
    uint32 const now = getMSTime();
    uint8 const* slot = ThorimChainWaitDue(state, boss) ? Known(state.rangedSlots, member->GetGUID()) : nullptr;
    std::optional<uint8> const orbIndex =
        slot && InCampCone(boss, orb, RangedSpot(*slot)) ? ThunderOrbIndex(orb) : std::nullopt;
    Position const* shelter = orbIndex && *orbIndex <= LAST_CHAIN_WAIT_ORB ? ShelterFor(*orbIndex, *slot) : nullptr;
    if (!shelter || InCampCone(boss, orb, *shelter) ||
        member->GetExactDist2d(*shelter) <= ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE ||
        !ThorimCampWalkBridgesChain(member, *slot, *shelter))
        return now;

    uint32 const setOffMs = ThorimChainWaitSetOff(state, boss);
    return ThorimWalkBeatsCone(member, *shelter, setOffMs) ? setOffMs : now;
}
}

bool ThorimCampWalkBridgesChain(Player* bot, uint8 slot, Position const& shelter)
{
    for (Player* member : OthersOnFloor(bot))
    {
        uint8 const* memberSlot = RangedSlotOf(member);
        float const jump = ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + bot->GetCombatReach() + member->GetCombatReach();
        if ((!memberSlot || *memberSlot != slot) && ThorimSegmentDistance2d(*member, *bot, shelter) <= jump)
            return true;
    }

    return false;
}

uint8 const* RangedSlotOf(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state ? Known(state->rangedSlots, bot->GetGUID()) : nullptr;
}

Position const& RangedSpot(uint8 slot) { return RANGED_SPOTS[std::min<uint8>(slot, ULDUAR_THORIM_RANGED_SLOTS - 1)]; }

Position ThorimRangedSpot(Player* bot, Unit* boss, uint8 slot)
{
    Position const& home = RangedSpot(slot);
    ThorimRangedShelter& held = Mine(bot).shelter;
    Unit* orb = ThorimLitOrb(bot);
    if (!orb)
    {
        held = {};
        return home;
    }

    if (held.orb != orb->GetGUID())
    {
        std::optional<uint8> const index = ThunderOrbIndex(orb);
        held = {};
        held.orb = index ? orb->GetGUID() : ObjectGuid::Empty;
        held.orbIndex = index.value_or(0);
    }

    Position const* shelter = held.orb ? ShelterFor(held.orbIndex, slot) : nullptr;
    held.sheltered = shelter && (held.sheltered || InCampCone(boss, orb, home));
    if (!held.sheltered)
        return home;

    if (CampChainWait(bot, boss, orb, slot, *shelter, held))
        return bot->GetPosition();

    if (!held.stepped &&
        (!held.stepSoughtMs ||
         GetMSTimeDiffToNow(held.stepSoughtMs) >= ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS) &&
        ConeStepWanted(bot, boss, orb, *shelter))
    {
        held.stepSoughtMs = getMSTime();
        Spot const step = ConeStepOrExit(bot, boss, orb, *shelter);
        held.stepped = step.has_value();
        held.step = step.value_or(Position());
    }

    return held.stepped ? held.step : *shelter;
}

bool ThorimCampSpotInLitCone(Player* bot, Position const& spot)
{
    Unit* boss = GetThorim(bot);
    Unit* orb = boss ? ThorimLitOrb(bot) : nullptr;
    return orb && InCampCone(boss, orb, spot);
}

bool ThorimCampUnderLitOrb(Player* bot)
{
    return PartOf(bot).OnRangedSpot() && ThorimPhase2Active(bot) &&
           bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD && ThorimLitOrb(bot);
}

bool ThorimCampInLitCone(Player* bot) { return ThorimCampUnderLitOrb(bot) && ThorimCampSpotInLitCone(bot, *bot); }

bool ThorimCampWalkEntersLitCone(Player* bot, Position const& spot)
{
    Unit* boss = GetThorim(bot);
    Unit* orb = boss ? ThorimLitOrb(bot) : nullptr;
    if (!orb)
        return false;

    auto const inCone = [boss, bearing = BearingTo(*boss, *orb)](Position const& at)
    { return InCone(boss, bearing, at, ULDUAR_THORIM_LIGHTNING_CHARGE_RANGED_MARGIN); };
    return !inCone(*bot) && WalkEnters(*bot, spot, inCone);
}

bool ThorimCampWaitingOnChain(Player* bot)
{
    ThorimMine const* mine = MineOf(bot);
    Unit* orb = mine && mine->shelter.chainWait ? ThorimLitOrb(bot) : nullptr;
    return orb && orb->GetGUID() == mine->shelter.orb && ThorimChainWaitDue(*ThorimStateOf(bot), GetThorim(bot));
}

void ThorimTickCampCastBreaks(ThorimEncounterState& state, Player* bot)
{
    if (!state.lightningOrbLitMs || !ThorimPhase2Active(bot) ||
        GetMSTimeDiffToNow(state.lightningOrbLitMs) >= ULDUAR_THORIM_LIGHTNING_CHARGE_WARNING_MS)
        return;

    Unit* boss = GetThorim(bot);
    Unit* orb = ThorimLitOrb(bot);
    if (!orb)
        return;

    int32 const leastMs = static_cast<int32>(ULDUAR_THORIM_CAMP_CAST_BREAK_MIN_MS);
    uint32 const now = getMSTime();
    for (Player* member : FloorMembers(bot))
    {
        Spell* cast = PinningCast(member);
        if (!cast)
            continue;

        ThorimMine& mine = state.mine[member->GetGUID()];
        if (mine.castBreakLitMs == state.lightningOrbLitMs || !TakesRangedSpot(member) ||
            !InCampCone(boss, orb, *member) ||
            cast->GetCastTimeRemaining() <=
                std::max(static_cast<int32>(CampSetOffMs(state, member, boss, orb) - now), leastMs))
            continue;

        mine.castBreakLitMs = state.lightningOrbLitMs;
        AiOf(member)->RequestSpellInterrupt();
    }
}

Spot ThorimCampBlizzardEscape(Player* bot)
{
    std::vector<HazardCircle> const circles = ThorimBlizzardCircles(bot);
    Unit* boss = GetThorim(bot);
    if (!boss || circles.empty())
        return std::nullopt;

    Position const home = ThorimPhase2Spot(bot, ThorimPhase2Role::Ranged).value_or(bot->GetPosition());
    Unit* orb = ThorimLitOrb(bot);
    auto const accept = [boss, orb](float x, float y)
    {
        return boss->GetExactDist2d(x, y) <= ULDUAR_THORIM_CAMP_MAX_BOSS_RANGE &&
               (!orb || !InCampCone(boss, orb, Position(x, y)));
    };
    HazardSweepCache cache;
    Spot clear;
    if (ThorimFrostNovaPending(bot) && !bot->HasUnitState(UNIT_STATE_ROOT))
    {
        std::vector<HazardCircle> clearOfNova = circles;
        clearOfNova.emplace_back(ThorimStateOf(bot)->sifSpot, ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS);
        clear = NearestClear(bot, clearOfNova, ULDUAR_THORIM_CAMP_BLIZZARD_ESCAPE_RADIUS, home, accept, &cache);
    }

    return clear ? clear
                 : NearestClear(bot, circles, ULDUAR_THORIM_CAMP_BLIZZARD_ESCAPE_RADIUS, home, accept, &cache);
}

void UpdateThorimCamp(ThorimEncounterState& state, Player* bot)
{
    if (bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD && ThorimPhase2Active(bot) &&
        PartOf(bot).OnRangedSpot())
        TakeSlot<ULDUAR_THORIM_RANGED_SLOTS>(state.rangedSlots, state.rangedSlotsTick, bot, &TakesRangedSpot,
                                             &FirstSlot);
}
}
