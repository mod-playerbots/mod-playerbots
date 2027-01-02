/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IcehowlCharge.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "Creature.h"
#include "IcehowlState.h"
#include "Map.h"
#include "NorthrendBeastsState.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SpellAuras.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace ToCNorthrendBeasts
{
namespace
{
constexpr float GATE_ANGLE_MIN = 1.0f;
constexpr float GATE_ANGLE_MAX = 2.0f;

constexpr uint32 CHARGE_LATCH_MAX_MS = 12000;

constexpr uint32 CHARGE_REFRESH_GAP_MS = 20000;

constexpr float DODGE_SEARCH_RADIUS = 30.0f;
constexpr float LANE_CIRCLE_SPACING = 4.0f;

void ResetCycle(IcehowlChargeState& state)
{
    state.inCycle = false;
    state.gazeTarget = ObjectGuid::Empty;
    state.frozen = false;
    state.latched = false;
    state.expired = false;
    state.latchMs = 0;
}

void LatchLane(IcehowlChargeState& state, float angle, uint32 now)
{
    float const cx = ARENA_CENTER.GetPositionX();
    float const cy = ARENA_CENTER.GetPositionY();
    float const cz = ARENA_CENTER.GetPositionZ();
    float const dx = std::cos(angle);
    float const dy = std::sin(angle);
    float const reach =
        angle > GATE_ANGLE_MIN && angle < GATE_ANGLE_MAX ? ICEHOWL_CHARGE_REACH_GATE : ICEHOWL_CHARGE_REACH;

    state.start = Position(cx - dx * ICEHOWL_CHARGE_BACK, cy - dy * ICEHOWL_CHARGE_BACK, cz);
    state.end = Position(cx + dx * reach, cy + dy * reach, cz);

    if (!state.latched)
    {
        state.latched = true;
        state.latchMs = now;
    }
}
}

void RefreshCharge(PlayerbotAI* botAI, IcehowlChargeState& state)
{
    uint32 const now = getMSTime();
    if (state.memoValid && state.memoMs == now)
        return;

    state.memoMs = now;
    state.memoValid = true;

    Unit* icehowl = GetEngagedBeast(botAI, NorthrendBeast::Icehowl);
    Creature* creature = icehowl ? icehowl->ToCreature() : nullptr;

    if (!creature || creature->GetReactState() != REACT_PASSIVE)
    {
        ResetCycle(state);
        return;
    }

    if (!state.inCycle || getMSTimeDiff(state.lastPassiveMs, now) > CHARGE_REFRESH_GAP_MS)
    {
        ResetCycle(state);
        state.inCycle = true;
        state.cycleMs = now;
    }

    state.lastPassiveMs = now;

    if (state.latched && getMSTimeDiff(state.latchMs, now) > CHARGE_LATCH_MAX_MS)
    {
        state.latched = false;
        state.expired = true;
    }

    Player* target = ObjectAccessor::GetPlayer(*creature, creature->GetTarget());
    bool const atCentre = creature->GetExactDist2d(ARENA_CENTER.GetPositionX(), ARENA_CENTER.GetPositionY()) <=
                          ICEHOWL_CENTRE_TOLERANCE;

    if (state.frozen)
        return;

    if (atCentre)
    {
        if (target && target->IsAlive())
        {
            state.gazeTarget = target->GetGUID();
            if (!state.expired)
                LatchLane(state, creature->GetAngle(target), now);
        }
    }
    else if (target || !state.gazeTarget.IsEmpty())
    {
        state.frozen = true;
        if (target && state.gazeTarget.IsEmpty())
            state.gazeTarget = target->GetGUID();

        if (!state.expired)
            LatchLane(state, creature->GetAngle(ARENA_CENTER.GetPositionX(), ARENA_CENTER.GetPositionY()), now);
    }
}

namespace
{
std::vector<HazardCircle> LaneCircles(Position const& start, Position const& end, float clearance)
{
    float const dx = end.GetPositionX() - start.GetPositionX();
    float const dy = end.GetPositionY() - start.GetPositionY();
    float const length = std::hypot(dx, dy);
    uint32 const steps = std::max<uint32>(1, static_cast<uint32>(std::ceil(length / LANE_CIRCLE_SPACING)));

    std::vector<HazardCircle> circles;
    circles.reserve(steps + 1);
    for (uint32 i = 0; i <= steps; ++i)
    {
        float const t = static_cast<float>(i) / static_cast<float>(steps);
        circles.emplace_back(
            Position(start.GetPositionX() + t * dx, start.GetPositionY() + t * dy, start.GetPositionZ()), clearance);
    }

    return circles;
}
}

bool IcehowlChargeLatched(PlayerbotAI* botAI, Position& start, Position& end)
{
    IcehowlChargeState const* state = ChargeStateOf(botAI);
    if (!state || !state->latched)
        return false;

    start = state->start;
    end = state->end;
    return true;
}

bool IcehowlChargeCycleActive(PlayerbotAI* botAI)
{
    IcehowlChargeState const* state = ChargeStateOf(botAI);
    if (!state || !state->inCycle)
        return false;

    return state->latched || getMSTimeDiff(state->cycleMs, getMSTime()) <= CHARGE_LATCH_MAX_MS;
}

float DistanceToIcehowlCharge(PlayerbotAI* botAI, float x, float y)
{
    Position start;
    Position end;
    if (!IcehowlChargeLatched(botAI, start, end))
        return std::numeric_limits<float>::max();

    return DistanceToIcehowlLane(start, end, x, y);
}

float DistanceToIcehowlLane(Position const& start, Position const& end, float x, float y)
{
    float const sx = start.GetPositionX();
    float const sy = start.GetPositionY();
    float const dx = end.GetPositionX() - sx;
    float const dy = end.GetPositionY() - sy;
    float const lengthSq = dx * dx + dy * dy;

    float t = lengthSq > 0.0f ? ((x - sx) * dx + (y - sy) * dy) / lengthSq : 0.0f;
    t = std::clamp(t, 0.0f, 1.0f);

    return std::hypot(x - (sx + t * dx), y - (sy + t * dy));
}

Position FindLaneClearSpot(Player* bot, Position const& start, Position const& end, float clearance,
                           std::vector<HazardCircle> const& pools, HazardSweepCache* sweep)
{
    std::vector<HazardCircle> hazards = LaneCircles(start, end, clearance);
    hazards.insert(hazards.end(), pools.begin(), pools.end());
    return FindNearestPositionClearOfHazards(
        bot, hazards, DODGE_SEARCH_RADIUS, 2.0f, static_cast<float>(M_PI) / 8.0f, nullptr,
        [&start, &end, clearance](float x, float y) { return DistanceToIcehowlLane(start, end, x, y) >= clearance; },
        sweep);
}

bool InAnyCircle(std::vector<HazardCircle> const& circles, Position const& at)
{
    return std::any_of(circles.begin(), circles.end(),
                       [&at](HazardCircle const& circle) { return circle.first.GetExactDist2d(at) < circle.second; });
}

bool IcehowlDazeNitroDue(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive() || !PlayerbotAI::IsMelee(bot) || !botAI->CanMove() ||
        bot->IsNonMeleeSpellCast(false, true, true) || !EncounterHelpers::NitroBoostsReady(bot))
        return false;

    Unit* icehowl = GetEngagedBeast(botAI, NorthrendBeast::Icehowl);
    Aura* daze = icehowl ? icehowl->GetAura(SPELL_STAGGERED_DAZE) : nullptr;
    if (!daze || daze->GetDuration() < ICEHOWL_DAZE_NITRO_MIN_LEFT_MS)
        return false;

    return bot->GetExactDist2d(icehowl) - ICEHOWL_MELEE_RANGE >= ICEHOWL_DAZE_NITRO_FROM;
}
}
