/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaWays.h"
#include "Timer.h"
#include <algorithm>
#include <limits>

namespace UldFreya
{
namespace
{
constexpr float WAY_MARGIN = 0.5f;
constexpr uint32 WAY_RETRY_MS = 500;
constexpr int BENDS = 2;
constexpr int BENDS_ROUND_A_POOL = 8;
constexpr float BEND_STANDOFF = 1.1f;
constexpr float ON_BEND = 1.0f;
constexpr float NO_WAY = std::numeric_limits<float>::max();

struct Stop
{
    Position at;
    Position end{};
    float left = NO_WAY;
};
}

Hazards WayPools(Player* bot, float range)
{
    return Join(Bombs(bot, range, ULDUAR_FREYA_NATURE_BOMB_AVOID_RADIUS + WAY_MARGIN),
                Beams(bot, range, ULDUAR_FREYA_UNSTABLE_SUN_BEAM_RADIUS + WAY_MARGIN));
}

Stands RingRound(Position const& centre, Position const& from, float radius, int stands)
{
    Stands ring;
    float const bearing = centre.GetAngle(&from);
    for (int i = 0; i < stands; ++i)
    {
        Point const at = Ahead({centre.GetPositionX(), centre.GetPositionY()}, bearing + i * 2.0f * RAID_PI / stands,
                               radius);
        ring.emplace_back(at.x, at.y, centre.GetPositionZ());
    }
    return ring;
}

std::optional<FreyaWay> WayTo(Player* bot, Stands const& stands, Hazards const& pools)
{
    std::vector<Stop> stops;
    for (Position const& stand : stands)
        if (Clear(stand, pools))
            stops.push_back({stand, stand, 0.0f});

    if (stops.empty())
        return std::nullopt;

    auto const walk = [bot](Stop const& stop) { return bot->GetExactDist2d(stop.at) + stop.left; };
    Stop const nearest = *std::ranges::min_element(stops, {}, walk);
    if (WalkKeepsOff(*bot, nearest.at, pools))
        return FreyaWay{nearest.at, nearest.end};

    std::size_t const ends = stops.size();
    for (auto const& [pool, keep] : pools)
        for (Position const& bend : RingRound(pool, *bot, keep * BEND_STANDOFF, BENDS_ROUND_A_POOL))
            if (Clear(bend, pools) && bot->GetExactDist2d(bend) > ON_BEND)
                stops.push_back({bend});

    for (int bend = 0; bend < BENDS; ++bend)
        for (std::size_t i = ends; i < stops.size(); ++i)
            for (Stop const& next : stops)
            {
                float const left = next.left + stops[i].at.GetExactDist2d(next.at);
                if (left < stops[i].left && WalkKeepsOff(stops[i].at, next.at, pools))
                {
                    stops[i].left = left;
                    stops[i].end = next.end;
                }
            }

    std::erase_if(stops, [&](Stop const& stop) { return stop.left == NO_WAY || !WalkKeepsOff(*bot, stop.at, pools); });
    if (stops.empty())
        return std::nullopt;

    Stop const first = *std::ranges::min_element(stops, {}, walk);
    return FreyaWay{first.left > 0.0f ? EncounterHelpers::ValidateStaticFloorPoint(bot, first.at) : first.at,
                    first.end};
}

bool WalkRound(RaidWalkAction& walk, Player* bot, FreyaHop& hop, Hazards const& pools,
               std::function<bool(Position const&)> const& stillGood,
               std::function<std::vector<Stands>()> const& choices)
{
    if (bot->isMoving() && Booked(walk, hop) && stillGood(hop.end) && Clear(hop.end, pools) &&
        WalkKeepsOff(*bot, hop.spot, pools))
        return false;

    if (hop.retryMs && GetMSTimeDiffToNow(hop.retryMs) < WAY_RETRY_MS)
        return walk.LetGo();

    for (Stands const& stands : choices())
        if (std::optional<FreyaWay> const way = WayTo(bot, stands, pools))
        {
            hop.end = way->end;
            return StepTo(walk, bot, hop, way->leg, MovementPriority::MOVEMENT_COMBAT);
        }

    hop.retryMs = getMSTime();
    return walk.LetGo();
}
}
