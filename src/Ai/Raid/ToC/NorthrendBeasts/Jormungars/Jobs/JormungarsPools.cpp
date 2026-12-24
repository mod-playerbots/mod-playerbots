/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsPools.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include "IcehowlCharge.h"
#include "JormungarsState.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace ToCNorthrendBeasts
{
namespace
{
constexpr uint32 SLIME_POOL_PUSH_PASSES = 2;
}

std::vector<HazardCircle> GetSlimePoolCircles(PlayerbotAI* botAI, uint32 ticks, float pad)
{
    std::vector<HazardCircle> circles;
    JormungarsState const* state = botAI ? JormungarsStateOf(botAI->GetBot()) : nullptr;
    if (!state)
        return circles;

    for (WormPool const& pool : state->pools)
        circles.emplace_back(pool.pos, PoolRadiusIn(pool, ticks) + pad);

    return circles;
}

Position PushOutOfSlimePools(PlayerbotAI* botAI, Position const& spot)
{
    std::vector<HazardCircle> const circles = GetSlimePoolCircles(botAI, WORM_POOL_SOON_TICKS, WORM_POOL_CLEARANCE_PAD);
    Position out = spot;
    for (uint32 pass = 0; pass < SLIME_POOL_PUSH_PASSES; ++pass)
    {
        for (HazardCircle const& circle : circles)
        {
            Position const& centre = circle.first;
            if (centre.GetExactDist2d(out) >= circle.second)
                continue;

            float const cx = centre.GetPositionX();
            float const cy = centre.GetPositionY();
            float angle =
                centre.GetExactDist2d(out) > FEET_CLEARANCE ? centre.GetAngle(&out) : centre.GetAngle(&ARENA_CENTER);
            Position pushed(cx + circle.second * std::cos(angle), cy + circle.second * std::sin(angle),
                            out.GetPositionZ());
            if (ARENA_CENTER.GetExactDist2d(pushed) > WORM_SPOT_FLOOR_RADIUS)
            {
                angle = centre.GetAngle(&ARENA_CENTER);
                pushed = Position(cx + circle.second * std::cos(angle), cy + circle.second * std::sin(angle),
                                  out.GetPositionZ());
            }

            out = pushed;
        }
    }

    return out;
}

bool InSlimePoolWithoutWorms(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive())
        return false;

    JormungarsState const* state = botAI ? JormungarsStateOf(botAI->GetBot()) : nullptr;
    if (!state || state->engaged)
        return false;

    uint32 const ticks = PoolTicksIn(PinnedCastRemainingMs(bot));
    return std::any_of(state->pools.begin(), state->pools.end(), [bot, ticks](WormPool const& pool)
                       { return pool.pos.GetExactDist2d(bot) < PoolRadiusIn(pool, ticks) + WORM_POOL_TRIGGER_PAD; });
}

bool FindSlimePoolExit(PlayerbotAI* botAI, Position& spot)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    JormungarsState const* state = bot ? JormungarsStateOf(bot) : nullptr;
    if (!state || state->pools.empty())
        return false;

    std::vector<HazardCircle> circles;
    for (WormPool const& pool : state->pools)
        circles.emplace_back(pool.pos, pool.radiusSoon + WORM_POOL_CLEARANCE_PAD);

    Position chargeStart;
    Position chargeEnd;
    bool const charge = IcehowlChargeLatched(botAI, chargeStart, chargeEnd);
    WormPath const path = PathFrom(bot, *state);
    auto const floor = [&](float x, float y, bool pathTest)
    {
        if (ARENA_CENTER.GetExactDist2d(x, y) > WORM_SPOT_FLOOR_RADIUS)
            return false;

        if (charge && DistanceToIcehowlLane(chargeStart, chargeEnd, x, y) < ICEHOWL_CHARGE_CLEARANCE)
            return false;

        return !pathTest || !PathBlocked(path, x, y, true);
    };

    std::function<bool(float, float)> inReach;
    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (target && target->IsAlive() && !PlayerbotAI::IsHeal(bot))
    {
        Position const at = target->GetPosition();
        float const reach = PlayerbotAI::IsRanged(bot)
                                ? botAI->GetRange("spell") + bot->GetCombatReach() + target->GetCombatReach() - 1.0f
                                : bot->GetMeleeRange(target) - 1.0f;
        inReach = [at, reach](float x, float y) { return at.GetExactDist2d(x, y) <= reach; };
    }

    HazardSweepCache sweep;
    Position const prefer = Jittered(bot->GetPosition(), bot->GetGUID());
    auto const search = [&](std::function<bool(float, float)> const& accept)
    {
        spot = FindNearestPositionClearOfHazards(bot, circles, WORM_SEARCH_RADIUS, 2.0f,
                                                 static_cast<float>(M_PI) / 8.0f, &prefer, accept, &sweep);
        return spot != Position();
    };

    if (inReach && search([&](float x, float y) { return floor(x, y, true) && inReach(x, y); }))
        return true;

    if (search([&](float x, float y) { return floor(x, y, true); }))
        return true;

    return search([&](float x, float y) { return floor(x, y, false); });
}
}
