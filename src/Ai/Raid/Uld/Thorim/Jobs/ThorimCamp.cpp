/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimCamp.h"

#include <algorithm>
#include <array>
#include <unordered_set>
#include <vector>

#include "EncounterHelpers.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "ThorimBlizzard.h"
#include "ThorimFrostNova.h"
#include "ThorimLightning.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include "Timer.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldThorim
{
namespace
{
std::array<Position, 7> const ULDUAR_THORIM_THUNDER_ORB_SPOTS = {
    Position(2145.50f, -222.62f, 433.30f), Position(2164.20f, -233.47f, 433.30f),
    Position(2164.55f, -293.00f, 433.30f), Position(2105.04f, -292.56f, 433.30f),
    Position(2092.95f, -263.00f, 433.30f), Position(2104.94f, -233.44f, 433.30f),
    Position(2124.30f, -222.60f, 433.30f)};

struct ThorimShelterSpot
{
    uint8 orbIndex;
    uint8 slot;
    Position spot;
};

std::array<ThorimShelterSpot, 13> const ULDUAR_THORIM_SHELTER_SPOTS = {{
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

std::array<uint8, 3> const ULDUAR_THORIM_CHAIN_WAIT_ORBS = {0, 1, 2};

bool ThorimThunderOrbIndex(Unit* orb, uint8& index)
{
    for (size_t i = 0; i < ULDUAR_THORIM_THUNDER_ORB_SPOTS.size(); ++i)
    {
        if (ULDUAR_THORIM_THUNDER_ORB_SPOTS[i].GetExactDist2d(orb->GetPositionX(), orb->GetPositionY()) <=
            ULDUAR_THORIM_THUNDER_ORB_MATCH_RADIUS)
        {
            index = static_cast<uint8>(i);
            return true;
        }
    }

    return false;
}

bool ThorimShelterFor(uint8 orbIndex, uint8 slot, Position& out)
{
    for (ThorimShelterSpot const& row : ULDUAR_THORIM_SHELTER_SPOTS)
    {
        if (row.orbIndex == orbIndex && row.slot == slot)
        {
            out = row.spot;
            return true;
        }
    }

    return false;
}

static bool ThorimCampConeSearch(Player* bot, Unit* boss, Unit* orb, Position const& shelter, float reach,
                                 Position& out, HazardSweepCache* cache = nullptr)
{
    if (reach < ULDUAR_THORIM_SWEEP_STEP)
        return false;

    std::vector<HazardCircle> circles;
    circles.emplace_back(boss->GetPosition(), ULDUAR_THORIM_CAMP_CONE_STEP_MIN_BOSS_RANGE);
    for (Position const& zone : ThorimBlizzardSpots(bot))
        circles.emplace_back(zone, ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE);

    float const coneBearing = BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY());
    float const halfWidth = ULDUAR_THORIM_LIGHTNING_CHARGE_CONE_ANGLE / 2.0f + ULDUAR_THORIM_CONE_STEP_MARGIN;
    bool const inZone = ThorimSpotUnderBlizzard(bot, *bot);
    auto const accept = [bot, boss, coneBearing, halfWidth, inZone](float x, float y)
    {
        if (x < ULDUAR_THORIM_ARENA_BOX_MIN_X || x > ULDUAR_THORIM_ARENA_BOX_MAX_X ||
            y < ULDUAR_THORIM_ARENA_BOX_MIN_Y || y > ULDUAR_THORIM_ARENA_BOX_MAX_Y ||
            boss->GetExactDist2d(x, y) > ULDUAR_THORIM_CAMP_MAX_BOSS_RANGE ||
            AbsAngleDelta(BearingFromBoss(boss, x, y), coneBearing) <= halfWidth)
            return false;

        return inZone || !ThorimWalkUnderBlizzard(bot, *bot, Position(x, y, bot->GetPositionZ()));
    };

    Position const spot = FindNearestPositionClearOfHazards(bot, circles, reach, ULDUAR_THORIM_SWEEP_STEP,
                                                            ULDUAR_THORIM_SWEEP_ANGLE_STEP, &shelter, accept, cache);
    if (spot == Position())
        return false;

    out = spot;
    return true;
}

static bool ThorimCampConeStep(Player* bot, Unit* boss, Unit* orb, Position const& shelter, Position& out,
                               uint32 setOffMs, bool shelterInCone = false, HazardSweepCache* cache = nullptr)
{
    float const coneReach = ThorimConeReach(bot, setOffMs);
    float const reach = shelterInCone ? coneReach : std::min(ULDUAR_THORIM_CAMP_CONE_STEP_RADIUS, coneReach);
    return ThorimCampConeSearch(bot, boss, orb, shelter, reach, out, cache);
}

static bool ThorimCampConeStepOrExit(Player* bot, Unit* boss, Unit* orb, Position const& shelter, bool shelterInCone,
                                     Position& out, bool& exited)
{
    exited = false;
    HazardSweepCache sweep;
    if (ThorimCampConeStep(bot, boss, orb, shelter, out, getMSTime(), shelterInCone, &sweep))
        return true;

    float const reach = shelterInCone ? ULDUAR_THORIM_CAMP_CONE_EXIT_RADIUS
                                      : std::min(ULDUAR_THORIM_CAMP_CONE_STEP_RADIUS, bot->GetExactDist2d(&shelter));
    exited = ThorimCampConeSearch(bot, boss, orb, shelter, reach, out, &sweep);
    return exited;
}

bool ThorimCampWalkTarget(PlayerbotAI* botAI, Player* bot, Unit* boss, Unit* orb, Position const& shelter,
                          Position& out)
{
    out = shelter;
    if (bot->HasUnitState(UNIT_STATE_ROOT) || !ThorimCampSpotInLitCone(botAI, *bot))
        return false;

    bool const shelterInCone = ThorimCampSpotInLitCone(botAI, shelter);
    if (!shelterInCone && (bot->GetExactDist2d(&shelter) <= ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE ||
                           ThorimWalkBeatsCone(bot, shelter, getMSTime())))
        return false;

    Position step;
    bool exited = false;
    if (!ThorimCampConeStepOrExit(bot, boss, orb, shelter, shelterInCone, step, exited))
        return false;

    out = step;
    return true;
}

bool ThorimCampChainWait(PlayerbotAI* botAI, Player* bot, Unit* boss, Unit* orb, uint8 slot, Position const& shelter,
                         ThorimRangedShelter& held)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    bool const due = state && ThorimChainWaitDue(*state, boss);

    if (held.chainChecked)
    {
        held.chainWait = held.chainWait && due;
        return held.chainWait;
    }

    held.chainChecked = true;
    if (!due ||
        std::find(ULDUAR_THORIM_CHAIN_WAIT_ORBS.begin(), ULDUAR_THORIM_CHAIN_WAIT_ORBS.end(), held.orbIndex) ==
            ULDUAR_THORIM_CHAIN_WAIT_ORBS.end())
        return false;

    Position walk;
    ThorimCampWalkTarget(botAI, bot, boss, orb, shelter, walk);
    if (bot->GetExactDist2d(&walk) <= ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE ||
        !ThorimCampWalkBridgesChain(bot, slot, walk))
        return false;

    uint32 const setOffMs = ThorimChainWaitSetOff(*state, boss);
    Position step;
    held.chainWait = !ThorimCampSpotInLitCone(botAI, *bot) ||
                     (!ThorimCampSpotInLitCone(botAI, shelter) && ThorimWalkBeatsCone(bot, shelter, setOffMs)) ||
                     ThorimCampConeStep(bot, boss, orb, shelter, step, setOffMs);
    return held.chainWait;
}

uint32 ThorimCampSetOffMs(ThorimEncounterState const& state, Player* member, Unit* boss, Unit* orb,
                          float coneBearing)
{
    auto const inCone = [boss, coneBearing](Position const& spot)
    {
        return InLightningChargeConeRanged(BearingFromBoss(boss, spot.GetPositionX(), spot.GetPositionY()),
                                           coneBearing);
    };

    uint32 const now = getMSTime();
    uint8 slot = 0;
    uint8 orbIndex = 0;
    Position shelter;
    if (!ThorimChainWaitDue(state, boss) || !RangedSlotOf(member, slot) || !inCone(RangedSpot(slot)) ||
        !ThorimThunderOrbIndex(orb, orbIndex) ||
        std::find(ULDUAR_THORIM_CHAIN_WAIT_ORBS.begin(), ULDUAR_THORIM_CHAIN_WAIT_ORBS.end(), orbIndex) ==
            ULDUAR_THORIM_CHAIN_WAIT_ORBS.end() ||
        !ThorimShelterFor(orbIndex, slot, shelter) || inCone(shelter) ||
        member->GetExactDist2d(&shelter) <= ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE ||
        !ThorimCampWalkBridgesChain(member, slot, shelter))
        return now;

    uint32 const setOffMs = ThorimChainWaitSetOff(state, boss);
    return ThorimWalkBeatsCone(member, shelter, setOffMs) ? setOffMs : now;
}
}

bool ThorimCampWalkBridgesChain(Player* bot, uint8 slot, Position const& shelter)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member == bot || !MemberCounts(member, bot->GetInstanceId()) || !member->IsInWorld() ||
            member->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
            continue;

        uint8 memberSlot = 0;
        if (RangedSlotOf(member, memberSlot) && memberSlot == slot)
            continue;

        float const jump = ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + bot->GetCombatReach() + member->GetCombatReach();
        if (ThorimSegmentDistance2d(*member, *bot, shelter) <= jump)
            return true;
    }

    return false;
}

void EnsureRangedSlot(ThorimEncounterState& state, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
    {
        state.rangedSlots[bot->GetGUID()] = 0;
        return;
    }

    uint32 const instanceId = bot->GetInstanceId();

    std::unordered_set<ObjectGuid> present;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (HoldsFormationSlot(member, instanceId) && TakesRangedSpot(member))
            present.insert(member->GetGUID());
    }

    for (auto itr = state.rangedSlots.begin(); itr != state.rangedSlots.end();)
        itr = present.count(itr->first) ? std::next(itr) : state.rangedSlots.erase(itr);

    if (state.rangedSlots.count(bot->GetGUID()))
        return;

    std::array<uint8, ULDUAR_THORIM_RANGED_SLOTS> load = {};
    for (auto const& assignment : state.rangedSlots)
        if (assignment.second < ULDUAR_THORIM_RANGED_SLOTS)
            ++load[assignment.second];

    uint8 chosen = 0;
    for (uint8 slot = 1; slot < ULDUAR_THORIM_RANGED_SLOTS; ++slot)
        if (load[slot] < load[chosen])
            chosen = slot;

    state.rangedSlots[bot->GetGUID()] = chosen;
}

bool RangedSlotOf(Player* bot, uint8& slot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state)
        return false;

    auto const itr = state->rangedSlots.find(bot->GetGUID());
    if (itr == state->rangedSlots.end())
        return false;

    slot = itr->second;
    return true;
}

Position const& RangedSpot(uint8 slot)
{
    static Position const* const spots[ULDUAR_THORIM_RANGED_SLOTS] = {
        &ULDUAR_THORIM_PHASE2_RANGE1_SPOT, &ULDUAR_THORIM_PHASE2_RANGE2_SPOT, &ULDUAR_THORIM_PHASE2_RANGE3_SPOT,
        &ULDUAR_THORIM_PHASE2_RANGE4_SPOT, &ULDUAR_THORIM_PHASE2_RANGE5_SPOT, &ULDUAR_THORIM_PHASE2_RANGE6_SPOT};

    return *spots[std::min<uint8>(slot, ULDUAR_THORIM_RANGED_SLOTS - 1)];
}

bool ThorimRangedSpot(PlayerbotAI* botAI, Player* bot, Unit* boss, uint8 slot, Position& out, uint8& orbIndex,
                      bool& stepped, bool& exited, bool& waiting)
{
    out = RangedSpot(slot);
    stepped = false;
    exited = false;
    waiting = false;

    Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL);

    ThorimRangedShelter& held = Mine(bot).shelter;

    if (!orb)
    {
        held = {};
        return false;
    }

    if (held.orb != orb->GetGUID())
    {
        held.orb = orb->GetGUID();
        held.sheltered = false;
        held.stepSoughtMs = 0;
        held.stepped = false;
        held.exited = false;
        held.chainChecked = false;
        held.chainWait = false;

        if (!ThorimThunderOrbIndex(orb, held.orbIndex))
            held.orb.Clear();
    }

    Position shelter;

    if (!held.sheltered && held.orb == orb->GetGUID())
    {
        float const bearing = BearingFromBoss(boss, out.GetPositionX(), out.GetPositionY());
        float const coneBearing = BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY());
        if (InLightningChargeConeRanged(bearing, coneBearing) && ThorimShelterFor(held.orbIndex, slot, shelter))
            held.sheltered = true;
    }

    if (!held.sheltered)
        return false;

    if (!ThorimShelterFor(held.orbIndex, slot, shelter))
    {
        held.sheltered = false;
        return false;
    }

    if (ThorimCampChainWait(botAI, bot, boss, orb, slot, shelter, held))
    {
        out = bot->GetPosition();
        orbIndex = held.orbIndex;
        waiting = true;
        return true;
    }

    if (!held.stepped &&
        (!held.stepSoughtMs ||
         GetMSTimeDiffToNow(held.stepSoughtMs) >= ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS) &&
        !bot->HasUnitState(UNIT_STATE_ROOT) && ThorimCampSpotInLitCone(botAI, *bot))
    {
        bool const shelterInCone = ThorimCampSpotInLitCone(botAI, shelter);
        if (shelterInCone || (bot->GetExactDist2d(&shelter) > ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE &&
                              !ThorimWalkBeatsCone(bot, shelter, getMSTime())))
        {
            held.stepSoughtMs = getMSTime();
            held.stepped =
                ThorimCampConeStepOrExit(bot, boss, orb, shelter, shelterInCone, held.step, held.exited);
        }
    }

    out = held.stepped ? held.step : shelter;
    orbIndex = held.orbIndex;
    stepped = held.stepped;
    exited = held.stepped && held.exited;
    return true;
}

bool ThorimCampSpotInLitCone(PlayerbotAI* botAI, Position const& spot)
{
    Unit* boss = GetThorim(botAI);
    if (!boss)
        return false;

    Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
    if (!orb)
        return false;

    return InLightningChargeConeRanged(BearingFromBoss(boss, spot.GetPositionX(), spot.GetPositionY()),
                                       BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY()));
}

bool ThorimCampWaitingOnChain(PlayerbotAI* botAI, Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    ThorimMine const* mine = MineOf(bot);
    if (!state || !mine || !mine->shelter.chainWait)
        return false;

    Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
    return orb && orb->GetGUID() == mine->shelter.orb && ThorimChainWaitDue(*state, GetThorim(botAI));
}

void ThorimTickCampCastBreaks(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    if (!state.lightningOrbLitMs || !ThorimPhase2Active(botAI) ||
        GetMSTimeDiffToNow(state.lightningOrbLitMs) >= ULDUAR_THORIM_LIGHTNING_CHARGE_WARNING_MS)
        return;

    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    Unit* boss = GetThorim(botAI);
    Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
    if (!group || !boss || !orb)
        return;

    float const coneBearing = BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY());
    uint32 const now = getMSTime();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = member ? GET_PLAYERBOT_AI(member) : nullptr;
        if (!memberAI || !MemberCounts(member, bot->GetInstanceId()) ||
            member->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD || member->HasUnitState(UNIT_STATE_ROOT))
            continue;

        Spell* cast = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!cast || cast->getState() != SPELL_STATE_PREPARING || !member->IsMovementPreventedByCasting())
            continue;

        ThorimMine& mine = state.mine[member->GetGUID()];
        if (mine.castBreakLitMs == state.lightningOrbLitMs ||
            ResolveThorimPhase2Role(memberAI, member) != ThorimPhase2Role::Ranged ||
            !InLightningChargeConeRanged(BearingFromBoss(boss, member->GetPositionX(), member->GetPositionY()),
                                         coneBearing))
            continue;

        int32 const setOffIn =
            std::max(static_cast<int32>(ThorimCampSetOffMs(state, member, boss, orb, coneBearing) - now), 0);
        if (cast->GetCastTimeRemaining() <=
            std::max(setOffIn, static_cast<int32>(ULDUAR_THORIM_CAMP_CAST_BREAK_MIN_MS)))
            continue;

        mine.castBreakLitMs = state.lightningOrbLitMs;
        memberAI->RequestSpellInterrupt();
    }
}

bool ThorimCampBlizzardEscape(PlayerbotAI* botAI, Player* bot, Position& out)
{
    if (!botAI || !bot)
        return false;

    Unit* boss = GetThorim(botAI);
    if (!boss)
        return false;

    std::vector<Position> const zones = ThorimBlizzardSpots(bot);
    if (zones.empty())
        return false;

    std::vector<HazardCircle> circles;
    circles.reserve(zones.size());
    for (Position const& zone : zones)
        circles.emplace_back(zone, ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE);

    Position spot;
    if (!TryGetThorimPhase2Spot(botAI, bot, ThorimPhase2Role::Ranged, spot))
        spot = bot->GetPosition();

    Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
    float const coneBearing = orb ? BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY()) : 0.0f;

    auto const accept = [boss, orb, coneBearing](float x, float y)
    {
        if (boss->GetExactDist2d(x, y) > ULDUAR_THORIM_CAMP_MAX_BOSS_RANGE)
            return false;

        return !orb || !InLightningChargeConeRanged(BearingFromBoss(boss, x, y), coneBearing);
    };

    Position clear;
    HazardSweepCache cache;
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (state && ThorimFrostNovaPending(bot) && !bot->HasUnitState(UNIT_STATE_ROOT))
    {
        std::vector<HazardCircle> clearOfNova = circles;
        clearOfNova.emplace_back(state->sifSpot, ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS);
        clear = FindNearestPositionClearOfHazards(bot, clearOfNova, ULDUAR_THORIM_CAMP_BLIZZARD_ESCAPE_RADIUS,
                                                  ULDUAR_THORIM_SWEEP_STEP, ULDUAR_THORIM_SWEEP_ANGLE_STEP, &spot,
                                                  accept, &cache);
    }

    if (clear == Position())
        clear = FindNearestPositionClearOfHazards(bot, circles, ULDUAR_THORIM_CAMP_BLIZZARD_ESCAPE_RADIUS,
                                                  ULDUAR_THORIM_SWEEP_STEP, ULDUAR_THORIM_SWEEP_ANGLE_STEP, &spot,
                                                  accept, &cache);
    if (clear == Position())
        return false;

    out = clear;
    return true;
}

void UpdateThorimCamp(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    if (bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD && ThorimPhase2Active(botAI) &&
        ResolveThorimPhase2Role(botAI, bot) == ThorimPhase2Role::Ranged)
        EnsureRangedSlot(state, bot);
}
}
