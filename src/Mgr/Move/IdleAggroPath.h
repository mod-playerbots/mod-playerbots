/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_IDLEAGGROPATH_H
#define PLAYERBOTS_IDLEAGGROPATH_H

#include <cmath>
#include <cstddef>

namespace playerbots::movement
{
template <typename Point>
struct IdleAggroReach
{
    Point Center;
    float Radius;
    float VerticalReach;
};

// Walks the path from the bot's position in steps of about one yard and reports whether any step enters
// the creature's aggro reach. A creature that can already reach the bot at its start is ignored, so a bot
// standing inside an aggro radius is never trapped there.
template <typename Path, typename Point, typename HasSight>
bool PathEntersIdleAggro(Path const& path, Point const& origin, IdleAggroReach<Point> const& reach, HasSight hasSight)
{
    auto const exposed = [&](float x, float y, float z)
    {
        float const dx = x - reach.Center.x;
        float const dy = y - reach.Center.y;
        float const dz = z - reach.Center.z;
        return std::abs(dz) <= reach.VerticalReach && dx * dx + dy * dy + dz * dz < reach.Radius * reach.Radius &&
               hasSight(x, y, z);
    };
    if (path.size() < 2 || exposed(origin.x, origin.y, origin.z))
        return false;

    for (std::size_t i = 1; i < path.size(); ++i)
    {
        auto const& start = i == 1 ? origin : path[i - 1];
        auto const& end = path[i];
        float const length = std::hypot(end.x - start.x, end.y - start.y, end.z - start.z);
        unsigned const steps = static_cast<unsigned>(std::ceil(length));
        for (unsigned step = 1; step <= steps; ++step)
        {
            float const t = static_cast<float>(step) / steps;
            if (exposed(std::lerp(start.x, end.x, t), std::lerp(start.y, end.y, t), std::lerp(start.z, end.z, t)))
                return true;
        }
    }
    return false;
}
}  // namespace playerbots::movement

#endif
