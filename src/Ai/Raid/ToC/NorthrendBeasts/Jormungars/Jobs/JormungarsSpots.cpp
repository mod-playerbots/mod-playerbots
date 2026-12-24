/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsSpots.h"

#include <cmath>
#include <functional>

#include "Player.h"

using namespace EncounterHelpers;

namespace ToCNorthrendBeasts
{
namespace
{
constexpr float CURE_DIRECT_INSET = 1.0f;
constexpr float CURE_PARTIAL_TURN = static_cast<float>(M_PI) / 8.0f;

bool DirectCureSpot(Player* bot, WormMovePlan const& plan, Position& spot)
{
    Position const& partner = plan.partnerPos;
    float const reach = plan.partnerReach - CURE_DIRECT_INSET;
    float const step = 2.0f * static_cast<float>(M_PI) / WORM_CURE_DIRECT_BEARINGS;
    bool found = false;
    float nearest = 0.0f;
    for (uint32 bearing = 0; bearing < WORM_CURE_DIRECT_BEARINGS; ++bearing)
    {
        float const angle = step * bearing;
        Position const candidate(partner.GetPositionX() + reach * std::cos(angle),
                                 partner.GetPositionY() + reach * std::sin(angle), partner.GetPositionZ());
        float const walk = bot->GetExactDist2d(candidate);
        if ((found && walk >= nearest) || !WormSpotStillSafe(plan, candidate))
            continue;

        spot = candidate;
        nearest = walk;
        found = true;
    }

    return found;
}

bool DetourCureSpot(Player* bot, WormMovePlan const& plan, Position& spot)
{
    if (!plan.acceptVia || !plan.escapeAccept)
        return false;

    Position const& partner = plan.partnerPos;
    float const reach = plan.partnerReach - CURE_DIRECT_INSET;
    float const step = 2.0f * static_cast<float>(M_PI) / WORM_CURE_DIRECT_BEARINGS;
    std::vector<Position> ends;
    for (uint32 bearing = 0; bearing < WORM_CURE_DIRECT_BEARINGS; ++bearing)
    {
        Position const end(partner.GetPositionX() + reach * std::cos(step * bearing),
                           partner.GetPositionY() + reach * std::sin(step * bearing), partner.GetPositionZ());
        if (ClearOfCircles(plan.urgentCircles, end))
            ends.push_back(end);
    }

    bool found = false;
    float shortest = 0.0f;
    for (uint32 bearing = 0; bearing < WORM_CURE_DIRECT_BEARINGS && !ends.empty(); ++bearing)
    {
        for (float leg = WORM_CURE_DETOUR_STEP; leg <= WORM_SEARCH_RADIUS; leg += WORM_CURE_DETOUR_STEP)
        {
            Position const via(bot->GetPositionX() + leg * std::cos(step * bearing),
                               bot->GetPositionY() + leg * std::sin(step * bearing), bot->GetPositionZ());
            if ((found && leg >= shortest) || !ClearOfCircles(plan.circles, via) ||
                !plan.escapeAccept(via.GetPositionX(), via.GetPositionY()))
                continue;

            for (Position const& end : ends)
            {
                float const walk = leg + via.GetExactDist2d(end);
                if ((found && walk >= shortest) || !plan.acceptVia(via, end.GetPositionX(), end.GetPositionY()))
                    continue;

                spot = via;
                shortest = walk;
                found = true;
            }
        }
    }

    return found;
}

bool PartialCureSpot(Player* bot, WormMovePlan const& plan, Position& spot)
{
    if (bot->GetExactDist2d(plan.partnerPos) <= WORM_SEARCH_RADIUS)
        return false;

    float const heading = bot->GetAngle(plan.partnerPos.GetPositionX(), plan.partnerPos.GetPositionY());
    for (float const turn : {0.0f, CURE_PARTIAL_TURN, -CURE_PARTIAL_TURN, 2.0f * CURE_PARTIAL_TURN,
                             -2.0f * CURE_PARTIAL_TURN})
    {
        float const x = bot->GetPositionX() + WORM_CURE_PARTIAL_STEP * std::cos(heading + turn);
        float const y = bot->GetPositionY() + WORM_CURE_PARTIAL_STEP * std::sin(heading + turn);
        Position const candidate(x, y, bot->GetPositionZ());
        if (ClearOfCircles(plan.circles, candidate) && (!plan.escapeAccept || plan.escapeAccept(x, y)))
        {
            spot = candidate;
            return true;
        }
    }

    return false;
}
}

bool ClearOfCircles(std::vector<HazardCircle> const& circles, Position const& spot)
{
    for (HazardCircle const& circle : circles)
        if (circle.first.GetExactDist2d(spot) < circle.second)
            return false;

    return true;
}

bool FindWormSpot(Player* bot, WormMovePlan const& plan, Position& spot, WormSpotTier& tier)
{
    auto const fits = [&plan](float x, float y)
    { return (!plan.accept || plan.accept(x, y)) && (!plan.roleAccept || plan.roleAccept(x, y)); };

    if (plan.hasStand && ClearOfCircles(plan.circles, plan.stand) && ClearOfCircles(plan.spreadCircles, plan.stand) &&
        fits(plan.stand.GetPositionX(), plan.stand.GetPositionY()))
    {
        spot = plan.stand;
        tier = WormSpotTier::Stand;
        return true;
    }

    HazardSweepCache sweep;
    std::vector<HazardCircle> const ownSpot = {{bot->GetPosition(), 0.0f}};
    auto const search = [&](std::vector<HazardCircle> const& hazards, std::function<bool(float, float)> const& accept,
                            WormSpotTier found)
    {
        Position const clear =
            FindNearestPositionClearOfHazards(bot, hazards.empty() ? ownSpot : hazards, WORM_SEARCH_RADIUS,
                                              SWEEP_DISTANCE_STEP, SWEEP_ANGLE_STEP, &plan.preferNear, accept, &sweep);
        if (clear == Position())
            return false;

        spot = clear;
        tier = found;
        return true;
    };

    if (plan.escapeFirst && search(plan.escapeCircles, plan.escapeAccept, WormSpotTier::Escape))
        return true;

    std::vector<HazardCircle> withSpread = plan.circles;
    withSpread.insert(withSpread.end(), plan.spreadCircles.begin(), plan.spreadCircles.end());
    if (search(withSpread, fits, WormSpotTier::Full))
        return true;

    if (plan.pairable)
    {
        std::vector<HazardCircle> withPair = plan.circles;
        withPair.insert(withPair.end(), plan.pairCircles.begin(), plan.pairCircles.end());
        if (search(withPair, fits, WormSpotTier::Pair))
            return true;
    }

    if (!plan.spreadStrict && !plan.spreadCircles.empty() && search(plan.circles, fits, WormSpotTier::NoSpread))
        return true;

    bool const cureWalk = IsWormCureReason(plan.reason);
    if (cureWalk && search(plan.circles, plan.accept, WormSpotTier::Partner))
        return true;

    if (plan.urgent)
    {
        if (!plan.escapeFirst && search(plan.escapeCircles, plan.escapeAccept, WormSpotTier::Escape))
            return true;

        if (plan.looseCircles.size() != plan.escapeCircles.size() &&
            search(plan.looseCircles, plan.escapeAccept, WormSpotTier::Loose))
            return true;
    }

    if (cureWalk)
    {
        if (DirectCureSpot(bot, plan, spot))
        {
            tier = WormSpotTier::Direct;
            return true;
        }

        if (DetourCureSpot(bot, plan, spot))
        {
            tier = WormSpotTier::Detour;
            return true;
        }

        if (PartialCureSpot(bot, plan, spot))
        {
            tier = WormSpotTier::Partial;
            return true;
        }
    }

    return plan.urgent && (search(plan.escapeCircles, plan.crossAccept, WormSpotTier::Cross) ||
                           (plan.looseCircles.size() != plan.escapeCircles.size() &&
                            search(plan.looseCircles, plan.crossAccept, WormSpotTier::Cross)));
}
}
