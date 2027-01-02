/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDGEOMETRY_H
#define PLAYERBOTS_RAIDGEOMETRY_H

#include <cmath>
#include <optional>

namespace RaidRows
{
inline constexpr float RAID_PI = 3.14159265358979f;

struct Point
{
    float x = 0.0f;
    float y = 0.0f;
};

struct Stance
{
    Point at;
    float facing = 0.0f;
};

inline float Radians(float degrees) { return degrees * RAID_PI / 180.0f; }
inline float Distance(Point from, Point to) { return std::hypot(to.x - from.x, to.y - from.y); }
inline float Bearing(Point from, Point to) { return std::atan2(to.y - from.y, to.x - from.x); }

inline Point Ahead(Point from, float bearing, float yards)
{
    return {from.x + yards * std::cos(bearing), from.y + yards * std::sin(bearing)};
}

inline bool InArc(Stance const& from, Point point, float degrees)
{
    return std::abs(std::remainder(Bearing(from.at, point) - from.facing, 2.0f * RAID_PI)) <= Radians(degrees) / 2.0f;
}

template <class Candidates, class Cost, class Allowed>
std::optional<Point> CheapestStand(Candidates const& candidates, Cost const& cost, Allowed const& allowed)
{
    std::optional<Point> best;
    float lowest = 0.0f;
    for (Point const& candidate : candidates)
    {
        float const price = cost(candidate);
        if ((best && price >= lowest) || !allowed(candidate))
            continue;

        best = candidate;
        lowest = price;
    }
    return best;
}

template <class Candidates, class Allowed>
std::optional<Point> FirstStand(Candidates const& candidates, Allowed const& allowed)
{
    return CheapestStand(candidates, [](Point const&) { return 0.0f; }, allowed);
}
}

#endif
