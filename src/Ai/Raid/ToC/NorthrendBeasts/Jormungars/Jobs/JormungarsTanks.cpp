/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsTanks.h"

#include <cmath>

#include "Creature.h"
#include "IcehowlCharge.h"
#include "JormungarsCure.h"
#include "JormungarsState.h"
#include "Map.h"
#include "NorthrendBeastsState.h"
#include "NorthrendBeastsTanks.h"
#include "Player.h"
#include "Timer.h"

namespace ToCNorthrendBeasts
{
namespace
{
constexpr float DRAG_LEAD = 10.0f;
constexpr uint32 DRAG_POOL_HORIZON_TICKS = 15;
constexpr float DRAG_OFFSETS = WORM_MELEE_RING + WORM_TANK_OFFSET + WORM_POOL_CLEARANCE_PAD;
constexpr float DRAG_STATIONARY_CLEARANCE = WORM_SWEEP_CLEARANCE + DRAG_OFFSETS;

float DragPoolClearance(WormPool const& pool) { return PoolRadiusIn(pool, DRAG_POOL_HORIZON_TICKS) + DRAG_OFFSETS; }
}

bool IsWormSpewing(PlayerbotAI* botAI, Unit* worm)
{
    JormungarsState const* state = worm && botAI ? JormungarsStateOf(botAI->GetBot()) : nullptr;
    WormRead const* read = state ? FindWorm(*state, worm->GetGUID()) : nullptr;
    return read && read->spewing;
}

bool IsWormSpewingAtOtherTank(PlayerbotAI* botAI, Unit* worm)
{
    Unit* victim = worm ? worm->GetVictim() : nullptr;
    Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
    return victimPlayer && victimPlayer != botAI->GetBot() && IsBeastsTank(victimPlayer) &&
           IsWormSpewing(botAI, worm);
}

bool GetMobileWormDrag(PlayerbotAI* botAI, Unit* worm, WormDragPlan& plan)
{
    plan = WormDragPlan();
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !worm || !bot->IsAlive())
        return false;

    JormungarsState const* state = JormungarsStateOf(bot);
    if (!state || !state->engaged)
        return false;

    if (GetBeastsTankDuty(botAI) != BeastsTankDuty::WormMobile ||
        GetBeastOfDuty(botAI, BeastsTankDuty::WormMobile) != worm)
        return false;

    if (IsWormSubmerged(worm) || worm->GetVictim() != bot || !IsWormMobile(worm))
        return false;

    Position chargeStart;
    Position chargeEnd;
    if (IcehowlChargeLatched(botAI, chargeStart, chargeEnd))
        return false;

    WormRead const* stationary = nullptr;
    for (WormRead const& other : state->worms)
        if (IsUp(other) && !other.mobile && other.guid != worm->GetGUID())
            stationary = &other;

    bool needed = stationary && worm->GetExactDist2d(stationary->pos) < WORM_SWEEP_CLEARANCE + WORM_MELEE_RING;
    for (WormPool const& pool : state->pools)
        if (worm->GetExactDist2d(pool.pos) < pool.radiusSoon + WORM_MELEE_RING)
            needed = true;

    Map* map = bot->FindMap();
    plan.edge = map && map->IsHeroic();
    if (plan.edge && ARENA_CENTER.GetExactDist2d(worm->GetPositionX(), worm->GetPositionY()) < WORM_EDGE_WORM_MIN)
        needed = true;

    if (!needed)
    {
        if (JormungarsMine* mine = Mine(bot))
            mine->dragNeededMs.reset();

        return false;
    }

    for (WormPool const& pool : state->pools)
    {
        float const clearance = DragPoolClearance(pool);
        plan.hazards.emplace_back(pool.pos, clearance);
        plan.poolsOnly.emplace_back(pool.pos, clearance);
    }

    if (stationary)
        plan.hazards.emplace_back(stationary->pos, DRAG_STATIONARY_CLEARANCE);

    float const dx = bot->GetPositionX() - worm->GetPositionX();
    float const dy = bot->GetPositionY() - worm->GetPositionY();
    float const heading = dx * dx + dy * dy > 0.01f ? std::atan2(dy, dx) : bot->GetOrientation();
    plan.preferNear = Position(bot->GetPositionX() + DRAG_LEAD * std::cos(heading),
                               bot->GetPositionY() + DRAG_LEAD * std::sin(heading), bot->GetPositionZ());
    return true;
}

bool MobileWormDragWaits(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive())
        return false;

    JormungarsState const* state = JormungarsStateOf(bot);
    JormungarsMine* mine = state && state->engaged ? Mine(bot) : nullptr;
    if (!mine)
        return false;

    ObjectGuid const self = bot->GetGUID();
    uint32 const now = getMSTime();
    if (!mine->dragNeededMs)
        mine->dragNeededMs = now;

    if (getMSTimeDiff(*mine->dragNeededMs, now) >= WORM_DRAG_CURE_WAIT_MS)
        return false;

    WormMember const* me = FindMember(*state, self);
    if (!me || !me->bile)
        return false;

    for (WormMember const& walker : state->roster)
    {
        if (!walker.toxin || walker.bile || walker.stuck || walker.pos.GetExactDist(me->pos) <= WORM_CURE_TRIGGER)
            continue;

        WormMember const* nearest = nullptr;
        float nearestDist = 0.0f;
        for (WormMember const& carrier : state->roster)
        {
            if (!carrier.bile || carrier.guid == walker.guid || !CureReachable(*state, walker, carrier))
                continue;

            float const dist = walker.pos.GetExactDist(carrier.pos);
            if (!nearest || dist < nearestDist)
            {
                nearest = &carrier;
                nearestDist = dist;
            }
        }

        if (nearest == me)
            return true;
    }

    return false;
}

bool OnWormFloor(float x, float y) { return ARENA_CENTER.GetExactDist2d(x, y) <= WORM_FLOOR_RADIUS; }

bool OnWormEdge(float x, float y)
{
    float const dist = ARENA_CENTER.GetExactDist2d(x, y);
    return dist >= WORM_EDGE_MIN && dist <= WORM_EDGE_MAX;
}
}
