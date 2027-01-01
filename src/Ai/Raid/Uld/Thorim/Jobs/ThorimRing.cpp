/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimRing.h"
#include "Map.h"
#include "PlayerbotAI.h"
#include "ThorimBlizzard.h"
#include "ThorimLightning.h"
#include "ThorimSlots.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include "Timer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

namespace UldThorim
{
namespace
{
constexpr float UNBOUNDED = std::numeric_limits<float>::max();
constexpr float TANK_CHAIN_CLEARANCE = ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + 2.0f * DEFAULT_COMBAT_REACH;
constexpr float RING_JUMP = ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + ULDUAR_THORIM_RING_CHAIN_MARGIN;

template <class Value>
using PerSlot = std::array<Value, ULDUAR_THORIM_MELEE_SLOTS>;

PerSlot<Position> const MELEE_SPOTS = {Position(2118.75f, -252.65f, 419.596f), Position(2110.75f, -244.65f, 419.359f),
                                       Position(2110.75f, -260.65f, 419.485f)};

bool TakesMeleeSlot(Player* member) { return !TakesRangedSpot(member) && !PlayerbotAI::IsTank(member); }

bool BearingInRingCone(float bearing, float coneBearing)
{
    return AbsAngleDelta(bearing, coneBearing) <=
           ULDUAR_THORIM_LIGHTNING_CHARGE_CONE_ANGLE / 2.0f + ULDUAR_THORIM_LIGHTNING_CHARGE_MARGIN;
}

float RingAnchorBearing(Unit* boss)
{
    Position const& tank = ULDUAR_THORIM_PHASE2_TANK_SPOT;
    Position const& offTank = ULDUAR_THORIM_PHASE2_OFFTANK_SPOT;
    return BearingTo(*boss, Position((tank.GetPositionX() + offTank.GetPositionX()) / 2.0f,
                                     (tank.GetPositionY() + offTank.GetPositionY()) / 2.0f));
}

float SlotBearing(float anchor, uint8 slot)
{
    static PerSlot<float> const offsets = {ULDUAR_THORIM_RING_SIDE_SLOT_BEARING, static_cast<float>(M_PI),
                                           2.0f * static_cast<float>(M_PI) - ULDUAR_THORIM_RING_SIDE_SLOT_BEARING};

    return Position::NormalizeOrientation(anchor + offsets[std::min<uint8>(slot, ULDUAR_THORIM_MELEE_SLOTS - 1)]);
}

Position RingSlotPoint(ThorimEncounterState const& state, Unit* boss, uint8 slot)
{
    return SpotAt(*boss, state.ringSlots[slot].composed, ULDUAR_THORIM_MELEE_RING_RADIUS);
}

struct RingNeighbours
{
    explicit RingNeighbours(Player* bot) : state(ThorimStateOf(bot)), own(MeleeSlotOf(bot))
    {
        latched = state && state->ringLatched && own;
    }

    uint8 const* SlotOf(Player* member) const { return Known(state->meleeSlots, member->GetGUID()); }
    bool SharesSlot(uint8 const* slot) const { return slot && *slot == *own; }

    ThorimEncounterState const* state;
    uint8 const* own;
    bool latched;
};

bool RingBodyBridgesChain(Player* bot, Unit* boss, Position const& spot)
{
    RingNeighbours const ring(bot);
    if (!ring.latched || bot->GetExactDist2d(spot) <= ULDUAR_THORIM_RING_CHAIN_MIN_STEP)
        return false;

    bool bridged = false;
    for (Player* member : OthersOnFloor(bot))
    {
        uint8 const* slot = ring.SlotOf(member);
        if (ring.SharesSlot(slot))
            continue;

        float const clearance = RING_JUMP + bot->GetCombatReach() + member->GetCombatReach();
        float const apart = slot ? 2.0f * ULDUAR_THORIM_MELEE_RING_RADIUS *
                                       std::sin(AbsAngleDelta(ring.state->ringSlots[*ring.own].composed,
                                                              ring.state->ringSlots[*slot].composed) /
                                                2.0f)
                                 : member->GetExactDist(spot);
        if (apart <= clearance)
            return false;

        bridged |= bot->IsWithinDist(member, RING_JUMP) ||
                   (slot && bot->GetExactDist2d(RingSlotPoint(*ring.state, boss, *slot)) <= clearance);
    }

    return bridged;
}

void RingStepChainBodies(Player* bot, Unit* boss, std::vector<HazardCircle>& slots, std::vector<HazardCircle>& camp)
{
    RingNeighbours const ring(bot);
    if (!ring.latched)
        return;

    PerSlot<bool> pointAdded{};
    for (Player* member : OthersOnFloor(bot))
    {
        float const clearance = RING_JUMP + bot->GetCombatReach() + member->GetCombatReach();
        uint8 const* slot = ring.SlotOf(member);
        if (!slot && !PlayerbotAI::IsTank(member))
            camp.emplace_back(member->GetPosition(), clearance);

        if (!slot || ring.SharesSlot(slot))
            continue;

        slots.emplace_back(member->GetPosition(), clearance);
        if (!std::exchange(pointAdded[*slot], true))
            slots.emplace_back(RingSlotPoint(*ring.state, boss, *slot), clearance);
    }
}

uint8 RingJumpGroups(Player* bot, Unit* boss, Position const& spot, bool slotPoints)
{
    RingNeighbours const ring(bot);
    if (!ring.latched)
        return 0;

    uint8 groups = 0;
    for (Player* member : OthersOnFloor(bot))
    {
        uint8 const* slot = ring.SlotOf(member);
        float const clearance = RING_JUMP + bot->GetCombatReach() + member->GetCombatReach();
        if (!ring.SharesSlot(slot) &&
            (member->GetExactDist2d(spot) <= clearance ||
             (slotPoints && slot && RingSlotPoint(*ring.state, boss, *slot).GetExactDist2d(spot) <= clearance)))
            groups |= 1u << (slot ? *slot : ULDUAR_THORIM_MELEE_SLOTS + (PlayerbotAI::IsTank(member) ? 0 : 1));
    }

    return groups;
}

bool RingSpotBeatsTheDeadband(Player* bot, Position const& spot)
{
    Unit* boss = GetThorim(bot);
    Unit* orb = boss ? ThorimLitOrb(bot) : nullptr;
    bool const spotInCone = orb && InRingCone(boss, orb, spot);
    if (orb && !spotInCone && InRingCone(boss, orb, *bot))
        return true;

    return !ThorimSpotUnderBlizzard(bot, spot) &&
           (ThorimSpotUnderBlizzard(bot, *bot) || (!spotInCone && boss && RingBodyBridgesChain(bot, boss, spot)));
}

PerSlot<bool> RingSlotsHeld(ThorimEncounterState const& state, Player* bot)
{
    PerSlot<bool> held{};
    for (Player* member : FloorMembers(bot))
        if (uint8 const* slot = Known(state.meleeSlots, member->GetGUID()))
            held[*slot] = true;

    return held;
}

bool RingBearingSeparated(float candidate, uint8 slot, PerSlot<float> const& taken, PerSlot<bool> const& held,
                          float anchor)
{
    if (AbsAngleDelta(candidate, anchor) < ULDUAR_THORIM_RING_SLOT_SEPARATION)
        return false;

    for (uint8 other = 0; other < ULDUAR_THORIM_MELEE_SLOTS; ++other)
        if (other != slot && held[other] &&
            AbsAngleDelta(candidate, taken[other]) < ULDUAR_THORIM_RING_SLOT_SEPARATION)
            return false;

    return true;
}

float RingPointTankClearance(Unit* boss, float bearing)
{
    Position const point = SpotAt(*boss, bearing, ULDUAR_THORIM_MELEE_RING_RADIUS);
    return std::min(ULDUAR_THORIM_PHASE2_TANK_SPOT.GetExactDist2d(point),
                    ULDUAR_THORIM_PHASE2_OFFTANK_SPOT.GetExactDist2d(point));
}

void RelatchRingAnchor(ThorimEncounterState& state, Unit* boss)
{
    Player* const holder = HeldBy(boss);
    if (boss->isMoving() || !holder || !PlayerbotAI::IsTank(holder))
        return;

    float const anchor = RingAnchorBearing(boss);
    float held = UNBOUNDED;
    float fresh = UNBOUNDED;
    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
    {
        held = std::min(held, RingPointTankClearance(boss, state.ringSlots[slot].latched));
        fresh = std::min(fresh, RingPointTankClearance(boss, SlotBearing(anchor, slot)));
    }

    if (held >= TANK_CHAIN_CLEARANCE || fresh < held + ULDUAR_THORIM_RING_ANCHOR_GAIN)
        return;

    PerSlot<uint8> order = {0, 1, 2};
    PerSlot<uint8> best = order;
    float bestWorst = UNBOUNDED;
    float bestTotal = UNBOUNDED;
    do
    {
        float worst = 0.0f;
        float total = 0.0f;
        for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
        {
            float const turn = AbsAngleDelta(state.ringSlots[slot].composed, SlotBearing(anchor, order[slot]));
            worst = std::max(worst, turn);
            total += turn;
        }

        if (worst < bestWorst || (worst <= bestWorst && total < bestTotal))
        {
            best = order;
            bestWorst = worst;
            bestTotal = total;
        }
    } while (std::next_permutation(order.begin(), order.end()));

    state.ringAnchor = anchor;
    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
        state.ringSlots[slot].composed = state.ringSlots[slot].latched = SlotBearing(anchor, best[slot]);

    std::vector<ObjectGuid> const arrived(state.ringArrived.begin(), state.ringArrived.end());
    for (ObjectGuid const& guid : arrived)
        state.ringArrived.erase(guid);
}

void ComposeRingSeparated(ThorimEncounterState& state, Unit* orb, float coneBearing, float step,
                          PerSlot<float> const& previous, PerSlot<bool> const& held)
{
    float const anchor = state.ringAnchor;
    float const span = 2.0f * static_cast<float>(M_PI) - 2.0f * ULDUAR_THORIM_RING_SLOT_SEPARATION;
    auto const at = [anchor](float offset) { return Position::NormalizeOrientation(anchor + offset); };
    std::vector<float> offsets;
    for (uint32 tick = 0; static_cast<float>(tick) * step <= span; ++tick)
    {
        float const offset = ULDUAR_THORIM_RING_SLOT_SEPARATION + static_cast<float>(tick) * step;
        if (!orb || !BearingInRingCone(at(offset), coneBearing))
            offsets.push_back(offset);
    }

    std::vector<uint8> order;
    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
        if (held[slot])
            order.push_back(slot);

    std::sort(order.begin(), order.end(),
              [&](uint8 first, uint8 second)
              {
                  return Position::NormalizeOrientation(state.ringSlots[first].latched - anchor) <
                         Position::NormalizeOrientation(state.ringSlots[second].latched - anchor);
              });

    float const tie = 0.0001f;
    float bestWorst = UNBOUNDED;
    float bestTotal = UNBOUNDED;
    float bestDrift = UNBOUNDED;
    PerSlot<size_t> picks{};
    PerSlot<size_t> best{};
    bool found = false;
    auto const search = [&](auto const& self, size_t depth, size_t from, float worst, float total, float moved) -> void
    {
        if (depth == order.size())
        {
            bool const better =
                worst < bestWorst - tie ||
                (worst <= bestWorst + tie &&
                 (total < bestTotal - tie || (total <= bestTotal + tie && moved < bestDrift)));
            if (!better)
                return;

            bestWorst = worst;
            bestTotal = total;
            bestDrift = moved;
            best = picks;
            found = true;
            return;
        }

        uint8 const slot = order[depth];
        for (size_t index = from; index < offsets.size(); ++index)
        {
            float const turned = AbsAngleDelta(at(offsets[index]), state.ringSlots[slot].latched);
            float const deeper = std::max(worst, turned);
            if (deeper > bestWorst + tie)
                continue;

            picks[depth] = index;
            size_t const after =
                std::lower_bound(offsets.begin(), offsets.end(), offsets[index] + ULDUAR_THORIM_RING_SLOT_SEPARATION) -
                offsets.begin();
            self(self, depth + 1, after, deeper, total + turned,
                 moved + AbsAngleDelta(at(offsets[index]), previous[slot]));
        }
    };
    search(search, 0, 0, 0.0f, 0.0f, 0.0f);

    for (size_t depth = 0; found && depth < order.size(); ++depth)
        state.ringSlots[order[depth]].composed = at(offsets[best[depth]]);
}

void SolveRingBearings(ThorimEncounterState& state, Player* bot, Unit* boss)
{
    if (!state.ringLatched)
    {
        state.ringAnchor = RingAnchorBearing(boss);
        for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
            state.ringSlots[slot].composed = state.ringSlots[slot].latched = SlotBearing(state.ringAnchor, slot);

        state.ringLatched = true;
    }

    Unit* orb = ThorimLitOrb(bot);
    ObjectGuid const orbGuid = orb ? orb->GetGUID() : ObjectGuid::Empty;
    if (orbGuid == state.ringOrb && !ScanDue(state.ringSolveMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        return;

    state.ringOrb = orbGuid;
    state.ringSolveMs = getMSTime();

    RelatchRingAnchor(state, boss);

    float const coneBearing = orb ? BearingTo(*boss, *orb) : 0.0f;
    PerSlot<bool> const held = RingSlotsHeld(state, bot);
    PerSlot<float> taken{};
    PerSlot<float> previous{};
    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
    {
        taken[slot] = state.ringSlots[slot].latched;
        previous[slot] = state.ringSlots[slot].composed;
    }

    float const step = 0.0349f;
    auto const nearestClear = [&](uint8 slot, bool separated) -> std::optional<float>
    {
        float const base = state.ringSlots[slot].latched;
        float const way = Position::NormalizeOrientation(previous[slot] - base) > float(M_PI) ? -1.0f : 1.0f;
        for (uint8 tick = 0; tick <= 90; ++tick)
            for (float const turn : {way, -way})
            {
                float const candidate = Position::NormalizeOrientation(base + turn * static_cast<float>(tick) * step);
                if ((!orb || !BearingInRingCone(candidate, coneBearing)) &&
                    (!separated || RingBearingSeparated(candidate, slot, taken, held, state.ringAnchor)))
                    return candidate;
            }

        return std::nullopt;
    };

    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
    {
        std::optional<float> answer = nearestClear(slot, true);
        if (!answer)
            answer = nearestClear(slot, false);

        taken[slot] = state.ringSlots[slot].composed = answer.value_or(state.ringSlots[slot].latched);
    }

    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
        if (held[slot] && !RingBearingSeparated(taken[slot], slot, taken, held, state.ringAnchor))
            return ComposeRingSeparated(state, orb, coneBearing, step, previous, held);
}

bool RingWalkCrossesLitCone(Player* bot, Position const& spot)
{
    Unit* boss = GetThorim(bot);
    Unit* orb = boss ? ThorimLitOrb(bot) : nullptr;
    if (!orb)
        return false;

    float const coneBearing = BearingTo(*boss, *orb);
    if (InCone(boss, coneBearing, *bot, ULDUAR_THORIM_CONE_STEP_MARGIN))
        return false;

    float const margin = InCone(boss, coneBearing, *bot, ULDUAR_THORIM_LIGHTNING_CHARGE_MARGIN)
                             ? ULDUAR_THORIM_CONE_STEP_MARGIN
                             : ULDUAR_THORIM_LIGHTNING_CHARGE_MARGIN;
    return WalkEnters(*bot, spot, [&](Position const& at) { return InCone(boss, coneBearing, at, margin); });
}

void ReleaseRingChainHold(ThorimRingChainHold& hold)
{
    if (hold.waiting)
    {
        hold.waiting = false;
        hold.released = true;
    }
}
}

uint8 const* MeleeSlotOf(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state ? Known(state->meleeSlots, bot->GetGUID()) : nullptr;
}

void UpdateThorimRing(ThorimEncounterState& state, Player* bot)
{
    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD || !ThorimPhase2Active(bot) || PartOf(bot).tank ||
        PartOf(bot).OnRangedSpot())
        return;

    TakeSlot<ULDUAR_THORIM_MELEE_SLOTS>(state.meleeSlots, state.meleeSlotsTick, bot, &TakesMeleeSlot, &FirstSlot);
    SolveRingBearings(state, bot, GetThorim(bot));
}

Spot ThorimRingSpot(Player* bot, Unit* boss)
{
    uint8 const* slot = MeleeSlotOf(bot);
    if (!slot)
        return std::nullopt;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    float const bearing =
        state->ringLatched ? state->ringSlots[*slot].composed : SlotBearing(RingAnchorBearing(boss), *slot);

    Position const point = SpotAt(*boss, bearing, ULDUAR_THORIM_MELEE_RING_RADIUS);
    float x = point.GetPositionX();
    float y = point.GetPositionY();
    float z = bot->GetMapWaterOrGroundLevel(x, y, boss->GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = boss->GetPositionZ();

    bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                                                   x, y, z, false);

    Position const candidate(x, y, z);
    if (boss->GetDistance(candidate) <= boss->GetMeleeRange(bot))
        return candidate;

    Position const& fixed = MELEE_SPOTS[*slot];
    bool const reached =
        boss->GetDistance(fixed) <= ULDUAR_THORIM_MELEE_RING_RADIUS + ULDUAR_THORIM_RING_ARRIVE_TOLERANCE;
    return reached ? Spot(fixed) : std::nullopt;
}

bool ThorimRingWantsMove(Player* bot, Position const& spot)
{
    if (RingWalkCrossesLitCone(bot, spot))
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    float const tolerance = state && state->ringArrived.count(bot->GetGUID())
                                ? ULDUAR_THORIM_RING_REPOSITION_TOLERANCE
                                : ULDUAR_THORIM_RING_ARRIVE_TOLERANCE;
    return bot->GetDistance(spot) > tolerance || RingSpotBeatsTheDeadband(bot, spot);
}

void ThorimTickChainLightning(ThorimEncounterState& state, Player* bot)
{
    if (!ThorimPhase2Active(bot))
        return;

    Unit* boss = GetThorim(bot);
    ThorimNoteChainLightning(state, boss);

    ThorimMine* mine = Known(state.mine, bot->GetGUID());
    if (mine && mine->chainHold.waiting &&
        (mine->chainHold.litMs != state.lightningOrbLitMs || !ThorimChainWaitDue(state, boss)))
        ReleaseRingChainHold(mine->chainHold);
}

bool ThorimRingChainWait(Player* bot, Position const& destination)
{
    ThorimEncounterState const* state = ThorimRingMeleeOnFloor(bot) ? ThorimStateOf(bot) : nullptr;
    if (!state || !state->lightningOrbLitMs)
        return false;

    Unit* boss = GetThorim(bot);
    ThorimRingChainHold& hold = Mine(bot).chainHold;
    if (hold.litMs != state->lightningOrbLitMs)
        hold = {state->lightningOrbLitMs, false, false};

    if (hold.released || !ThorimChainWaitDue(*state, boss) ||
        bot->GetExactDist2d(destination) <= ULDUAR_THORIM_RING_CHAIN_MIN_STEP || ThorimSlowedByBlizzard(bot))
    {
        ReleaseRingChainHold(hold);
        return false;
    }

    if (!hold.waiting && !(RingJumpGroups(bot, boss, destination, true) & ~RingJumpGroups(bot, boss, *bot, false)))
        return false;

    Unit* orb = ThorimLitOrb(bot);
    if (orb && InRingCone(boss, orb, *bot) &&
        !ThorimWalkBeatsCone(bot, destination, ThorimChainWaitSetOff(*state, boss)))
    {
        ReleaseRingChainHold(hold);
        return false;
    }

    hold.waiting = true;
    return true;
}

bool ThorimRingWaitingOnChain(Player* bot)
{
    ThorimMine const* mine = MineOf(bot);
    if (!mine || !mine->chainHold.waiting)
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    return mine->chainHold.litMs == state->lightningOrbLitMs && ThorimChainWaitDue(*state, GetThorim(bot));
}

bool ThorimKillingSpreeHeld(Player* bot)
{
    if (!ThorimRingMeleeOnFloor(bot))
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->lightningOrbLastLitMs)
        return true;

    uint32 const sinceLitMs = GetMSTimeDiffToNow(state->lightningOrbLastLitMs);
    return sinceLitMs < ULDUAR_THORIM_KILLING_SPREE_OPEN_MS || sinceLitMs > ULDUAR_THORIM_KILLING_SPREE_CLOSE_MS;
}

bool ThorimMeleeRingSettled(Player* bot)
{
    if (GetThorimPhase2Role(bot) != ThorimPhase2Role::MeleeRing || !ThorimRingMeleeOnFloor(bot))
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && (state->ringArrived.count(bot->GetGUID()) || state->ringStepped.count(bot->GetGUID()) ||
                     ThorimRingWaitingOnChain(bot));
}

bool ThorimRingMeleeOnFloor(Player* bot)
{
    return bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD && ThorimPhase2Active(bot) &&
           GetThorimPhase2Role(bot) == ThorimPhase2Role::MeleeRing;
}

bool ThorimRingBlizzardCovered(Player* bot, Position const& ringPoint)
{
    bool const covered = ThorimSpotUnderBlizzard(bot, ringPoint) || ThorimRingBlizzardAhead(bot, ringPoint) ||
                         (bot->GetExactDist2d(ringPoint) > ULDUAR_THORIM_RING_ARRIVE_TOLERANCE &&
                          !ThorimSpotUnderBlizzard(bot, *bot) && ThorimWalkUnderBlizzard(bot, *bot, ringPoint));

    ThorimEncounterState& state = WriteThorimState(bot);
    if (covered == (state.ringStepped.count(bot->GetGUID()) > 0))
        return covered;

    if (covered)
        state.ringStepped.insert(bot->GetGUID());
    else
        state.ringStepped.erase(bot->GetGUID());

    state.ringArrived.erase(bot->GetGUID());
    return covered;
}

Spot ThorimRingBlizzardStep(Player* bot)
{
    if (!ThorimRingMeleeOnFloor(bot))
        return std::nullopt;

    Unit* boss = GetThorim(bot);
    Unit* orb = ThorimLitOrb(bot);
    float const coneBearing = orb ? BearingTo(*boss, *orb) : 0.0f;
    auto const outOfCone = [boss, orb, coneBearing](Position const& at)
    { return !orb || !InCone(boss, coneBearing, at, ULDUAR_THORIM_LIGHTNING_CHARGE_MARGIN); };

    bool const clearHere =
        !ThorimSpotUnderBlizzard(bot, *bot) && !ThorimRingBlizzardAhead(bot, *bot) && outOfCone(*bot);
    if (clearHere && !ThorimRingSteppedOut(bot))
        return std::nullopt;

    Spot const ring = ThorimPhase2Spot(bot, ThorimPhase2Role::MeleeRing);
    if (!ring || !ThorimRingBlizzardCovered(bot, *ring))
        return std::nullopt;

    auto const clearOf = [](std::vector<HazardCircle> const& bodies, Position const& at)
    {
        return std::none_of(bodies.begin(), bodies.end(), [&at](HazardCircle const& body)
                            { return body.first.GetExactDist2d(at) <= body.second; });
    };

    std::vector<HazardCircle> otherSlots;
    std::vector<HazardCircle> camp;
    RingStepChainBodies(bot, boss, otherSlots, camp);
    if (clearHere && clearOf(otherSlots, *bot))
        return std::nullopt;

    std::vector<HazardCircle> circles = ThorimBlizzardCircles(bot);
    std::vector<std::pair<Position, Position>> const pathAhead = ThorimBlizzardPathAhead(bot);
    auto const clearOfPath = [&pathAhead](Position const& at)
    {
        return std::none_of(pathAhead.begin(), pathAhead.end(), [&at](std::pair<Position, Position> const& leg)
                            { return ThorimSegmentDistance2d(at, leg.first, leg.second) <
                                     ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE; });
    };

    auto const allows = [&](ThorimStepPass const& pass, Position const& at)
    {
        return InsideArenaWalls(at.GetPositionX(), at.GetPositionY()) && outOfCone(at) &&
               !ThorimRingBlizzardAhead(bot, at) &&
               (!pass.pastRing || boss->GetExactDist2d(at) >= ULDUAR_THORIM_MELEE_RING_RADIUS) &&
               (!pass.clearOfSlots || clearOf(otherSlots, at)) && (!pass.clearOfCamp || clearOf(camp, at)) &&
               (!pass.clearOfPath || clearOfPath(at)) && !RingWalkCrossesLitCone(bot, at) &&
               (!pass.clearOfTanks ||
                (ULDUAR_THORIM_PHASE2_TANK_SPOT.GetExactDist2d(at) >= TANK_CHAIN_CLEARANCE &&
                 ULDUAR_THORIM_PHASE2_OFFTANK_SPOT.GetExactDist2d(at) >= TANK_CHAIN_CLEARANCE));
    };

    float const stepRadius = ULDUAR_THORIM_RING_BLIZZARD_STEP_RADIUS;
    float const lastRadius = ULDUAR_THORIM_RING_BLIZZARD_LAST_STEP_RADIUS;
    ThorimBlizzardStep& held = Mine(bot).blizzardStep;
    if (held.seenMs && GetMSTimeDiffToNow(held.seenMs) <= ULDUAR_THORIM_RING_BLIZZARD_KEEP_MS &&
        (!clearHere || held.pass.clearOfSlots) && bot->GetExactDist2d(held.at) <= lastRadius &&
        !ThorimSpotUnderBlizzard(bot, held.at) && allows(held.pass, held.at))
    {
        held.seenMs = getMSTime();
        return held.at;
    }

    HazardSweepCache cache;
    for (ThorimStepPass const pass : {ThorimStepPass{lastRadius, true, true, true, true, true},
                                      ThorimStepPass{lastRadius, true, true, true, false, true},
                                      ThorimStepPass{lastRadius, true, true, false, false, true},
                                      ThorimStepPass{lastRadius, true, false, false, false, true},
                                      ThorimStepPass{stepRadius, true, true, true, true, false},
                                      ThorimStepPass{stepRadius, true, true, true, false, false},
                                      ThorimStepPass{stepRadius, true, true, false, false, false},
                                      ThorimStepPass{stepRadius, true, false, false, false, false},
                                      ThorimStepPass{lastRadius, false, false, false, false, false}})
    {
        if ((pass.clearOfCamp && camp.empty()) || (pass.clearOfSlots && !pass.clearOfCamp && otherSlots.empty()) ||
            (pass.clearOfPath && pathAhead.empty()) || (clearHere && !pass.clearOfSlots))
            continue;

        auto const accept = [&](float x, float y) { return allows(pass, Position(x, y, 0.0f)); };
        if (Spot const step = NearestClear(bot, circles, pass.radius, *ring, accept, &cache))
        {
            held = {getMSTime(), pass, *step};
            return step;
        }
    }

    if (!orb || clearHere || !InCone(boss, coneBearing, *bot, ULDUAR_THORIM_CONE_STEP_MARGIN))
        return std::nullopt;

    auto const coneExit = [&](float x, float y)
    { return InsideArenaWalls(x, y) && !InCone(boss, coneBearing, Position(x, y), ULDUAR_THORIM_CONE_STEP_MARGIN); };

    for (float const zoneClearance : {ULDUAR_THORIM_BLIZZARD_ZONE_REACH, 0.0f})
    {
        for (HazardCircle& circle : circles)
            circle.second = zoneClearance;

        if (Spot const step = NearestClear(bot, circles, lastRadius, *ring, coneExit, &cache))
            return step;
    }

    return std::nullopt;
}

bool ThorimRingSteppedOut(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->ringStepped.count(bot->GetGUID()) &&
           bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD && ThorimPhase2Active(bot);
}
}
