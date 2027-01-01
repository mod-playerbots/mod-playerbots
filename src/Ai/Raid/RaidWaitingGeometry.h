/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDWAITINGGEOMETRY_H
#define PLAYERBOTS_RAIDWAITINGGEOMETRY_H

#include "RaidGeometry.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace RaidWaitingGeometry
{
using RaidRows::Ahead;
using RaidRows::Bearing;
using RaidRows::Distance;
using RaidRows::Point;
using RaidRows::Radians;
using RaidRows::RAID_PI;

inline constexpr float RING_SLACK = 1.1f;
inline constexpr float RING_INNER_SLACK = 1.06f;
inline constexpr float RING_STEP_DEGREES = 40.0f;
inline constexpr float EDGE_SLACK = 0.25f;
inline constexpr float AT_STOP = 1.5f;

struct KeepOut
{
    Point centre;
    float radius = 0.0f;
};

inline float LegGap(Point from, Point to, Point centre)
{
    float const dx = to.x - from.x;
    float const dy = to.y - from.y;
    float const lengthSq = dx * dx + dy * dy;
    float const along =
        lengthSq > 0.0f ? std::clamp(((centre.x - from.x) * dx + (centre.y - from.y) * dy) / lengthSq, 0.0f, 1.0f)
                        : 0.0f;
    return Distance({from.x + dx * along, from.y + dy * along}, centre);
}

inline bool LegClear(Point from, Point to, KeepOut const& keepOut)
{
    return LegGap(from, to, keepOut.centre) >= keepOut.radius;
}

inline float SegmentGap(Point a, Point b, Point c, Point d)
{
    auto const side = [](Point from, Point to, Point point)
    { return (to.x - from.x) * (point.y - from.y) - (to.y - from.y) * (point.x - from.x); };
    if (side(a, b, c) * side(a, b, d) < 0.0f && side(c, d, a) * side(c, d, b) < 0.0f)
        return 0.0f;

    return std::min({LegGap(a, b, c), LegGap(a, b, d), LegGap(c, d, a), LegGap(c, d, b)});
}

inline float RouteGap(Point from, Point to, std::vector<Point> const& route)
{
    float gap = std::numeric_limits<float>::max();
    for (std::size_t i = 0; i < route.size(); ++i)
        gap = std::min(gap, SegmentGap(from, to, route[i], route[(i + 1) % route.size()]));

    return gap;
}

inline KeepOut CoverRouteAhead(KeepOut const& keepOut, float bearing, std::vector<Point> const& route)
{
    float ahead = 0.0f;
    for (Point const& point : route)
        if (Distance(point, keepOut.centre) < keepOut.radius)
            ahead = std::max(ahead, (point.x - keepOut.centre.x) * std::cos(bearing) +
                                        (point.y - keepOut.centre.y) * std::sin(bearing));

    return {keepOut.centre, keepOut.radius + ahead};
}

inline std::optional<float> YardsToStop(Point from, std::vector<Point> const& route, std::size_t next, Point stop,
                                        float atLeast)
{
    float yards = 0.0f;
    for (std::size_t i = 0; i < 2 * route.size(); ++i)
    {
        Point const node = route[(next + i) % route.size()];
        yards += Distance(from, node);
        if (yards >= atLeast && Distance(node, stop) <= AT_STOP)
            return yards;

        from = node;
    }

    return std::nullopt;
}

inline float NoticedAhead(Point from, KeepOut const& boss, std::vector<Point> const& company)
{
    float const length = Distance(from, boss.centre);
    if (length <= boss.radius)
        return 0.0f;

    float const dx = (boss.centre.x - from.x) / length;
    float const dy = (boss.centre.y - from.y) / length;
    float ahead = 0.0f;
    for (Point const& member : company)
    {
        float const along = (member.x - from.x) * dx + (member.y - from.y) * dy;
        float const aside = (member.y - from.y) * dx - (member.x - from.x) * dy;
        if (std::fabs(aside) >= boss.radius)
            continue;

        float const noticed = along - std::sqrt(boss.radius * boss.radius - aside * aside);
        ahead = std::max(ahead, length - boss.radius - std::max(noticed, 0.0f));
    }

    return ahead;
}

inline std::vector<Point> CompanyRoute(Point centre, std::vector<Point> const& company)
{
    std::vector<Point> route;
    for (Point const& member : company)
    {
        route.push_back(centre);
        route.push_back(member);
    }

    return route;
}

inline Point PlaceOnWay(Point from, Point spot, KeepOut const& keepOut)
{
    if (Distance(spot, keepOut.centre) >= keepOut.radius)
        return spot;

    float const radius = keepOut.radius + EDGE_SLACK;
    if (Distance(from, keepOut.centre) <= radius)
        return Ahead(keepOut.centre, Bearing(keepOut.centre, from), radius);

    float outside = 0.0f;
    float inside = 1.0f;
    for (int halving = 0; halving < 20; ++halving)
    {
        float const middle = (outside + inside) / 2.0f;
        Point const at{from.x + (spot.x - from.x) * middle, from.y + (spot.y - from.y) * middle};
        (Distance(at, keepOut.centre) >= radius ? outside : inside) = middle;
    }

    return {from.x + (spot.x - from.x) * outside, from.y + (spot.y - from.y) * outside};
}

inline Point NextLeg(Point from, Point to, KeepOut const& keepOut)
{
    if (LegClear(from, to, keepOut))
        return to;

    float const ring = keepOut.radius * RING_SLACK;
    float const bearing = Bearing(keepOut.centre, from);
    if (Distance(from, keepOut.centre) < keepOut.radius * RING_INNER_SLACK)
        return Ahead(keepOut.centre, bearing, ring);

    float const turn = std::remainder(Bearing(keepOut.centre, to) - bearing, 2.0f * RAID_PI);
    float const step = std::min(std::abs(turn), Radians(RING_STEP_DEGREES));
    return Ahead(keepOut.centre, bearing + std::copysign(step, turn), ring);
}

enum class Seat : std::uint8_t
{
    Tank,
    Melee,
    Caster,
    Army
};

inline constexpr float TANK_GAP = 1.0f;
inline constexpr float TANK_SPACING = 4.0f;
inline constexpr float MELEE_BEHIND_TANKS = 4.0f;
inline constexpr float SEAT_SPACING = 3.0f;
inline constexpr std::size_t MELEE_PER_ROW = 5;
inline constexpr std::size_t CASTERS_PER_ROW = 9;
inline constexpr std::size_t BLOCK_TANKS = 3;
inline constexpr float BLOCK_OTHER_TANKS = 1.0f;
inline constexpr float BLOCK_CASTERS = 10.0f;
inline constexpr float BLOCK_ARMY = 20.0f;

inline float SideStep(std::size_t index)
{
    float const steps = static_cast<float>((index + 1) / 2);
    return index % 2 ? steps : -steps;
}

inline Point DefaultPlace(KeepOut const& keepOut, float bearing, float castRadius, Seat seat, std::size_t index)
{
    float const front = keepOut.radius + TANK_GAP;
    if (seat == Seat::Tank)
        return Ahead(Ahead(keepOut.centre, bearing, front), bearing + RAID_PI / 2.0f, SideStep(index) * TANK_SPACING);

    if (seat == Seat::Melee)
    {
        float const row = static_cast<float>(index / MELEE_PER_ROW);
        return Ahead(Ahead(keepOut.centre, bearing, front + MELEE_BEHIND_TANKS + row * SEAT_SPACING),
                     bearing + RAID_PI / 2.0f, SideStep(index % MELEE_PER_ROW) * SEAT_SPACING);
    }

    float const radius =
        std::max(castRadius, front) + static_cast<float>(index / CASTERS_PER_ROW) * SEAT_SPACING;
    return Ahead(keepOut.centre, bearing + SideStep(index % CASTERS_PER_ROW) * SEAT_SPACING / radius, radius);
}

inline Point BlockPlace(Point front, float bearing, Seat seat, std::size_t index)
{
    float const aside = bearing + RAID_PI / 2.0f;
    if (seat == Seat::Tank && index >= BLOCK_TANKS)
        return BlockPlace(front, bearing, Seat::Melee, index - BLOCK_TANKS);

    if (seat == Seat::Tank)
        return Ahead(Ahead(front, bearing, index ? BLOCK_OTHER_TANKS : 0.0f), aside, SideStep(index) * TANK_SPACING);

    std::size_t const perRow = seat == Seat::Melee ? MELEE_PER_ROW : CASTERS_PER_ROW;
    float const firstRow = seat == Seat::Melee    ? MELEE_BEHIND_TANKS
                           : seat == Seat::Caster ? BLOCK_CASTERS
                                                  : BLOCK_ARMY;
    float const behind = firstRow + static_cast<float>(index / perRow) * SEAT_SPACING;
    return Ahead(Ahead(front, bearing, behind), aside, SideStep(index % perRow) * SEAT_SPACING);
}
}  // namespace RaidWaitingGeometry

#endif
