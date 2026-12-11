/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_ULDYOGGSARONPORTALRUN_H
#define PLAYERBOTS_RAID_ULDYOGGSARONPORTALRUN_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace YoggSaronPortalRun
{
inline constexpr float RAY_SPEED = 6.0f;
inline constexpr float RAY_CLEAR = 4.5f;
inline constexpr float STEP_S = 0.1f;
inline constexpr float SWAP_GAIN = 1.0f;
inline constexpr int NO_SPOT = -1;

struct Point
{
    float x = 0.0f;
    float y = 0.0f;
};

inline float Distance(Point const& a, Point const& b) { return std::hypot(a.x - b.x, a.y - b.y); }

inline bool Outruns(Point const& from, Point const& to, float speed, std::vector<Point> const& rays)
{
    if (speed <= 0.0f)
        return false;

    float const total = Distance(from, to) / speed;
    int const steps = static_cast<int>(std::ceil(total / STEP_S));
    for (int step = 0; step <= steps; ++step)
    {
        float const share = steps ? static_cast<float>(step) / static_cast<float>(steps) : 1.0f;
        Point const at{from.x + (to.x - from.x) * share, from.y + (to.y - from.y) * share};
        for (Point const& ray : rays)
            if (Distance(at, ray) - RAY_SPEED * total * share < RAY_CLEAR)
                return false;
    }

    return true;
}

inline void Relieve(std::vector<Point> const& walkers, std::vector<bool> const& fixed, std::vector<Point> const& spots,
                    std::vector<int>& taken)
{
    auto const walk = [&](std::size_t walker, int spot) { return Distance(walkers[walker], spots[spot]); };

    for (bool better = true; better;)
    {
        better = false;
        for (std::size_t i = 0; i < taken.size(); ++i)
        {
            if (fixed[i] || taken[i] == NO_SPOT)
                continue;

            for (int spot = 0; spot < static_cast<int>(spots.size()); ++spot)
            {
                if (std::find(taken.begin(), taken.end(), spot) == taken.end() &&
                    walk(i, spot) + SWAP_GAIN < walk(i, taken[i]))
                {
                    taken[i] = spot;
                    better = true;
                }
            }

            for (std::size_t j = i + 1; j < taken.size(); ++j)
            {
                if (fixed[j] || taken[j] == NO_SPOT)
                    continue;

                float const now = std::max(walk(i, taken[i]), walk(j, taken[j]));
                if (std::max(walk(i, taken[j]), walk(j, taken[i])) + SWAP_GAIN < now)
                {
                    std::swap(taken[i], taken[j]);
                    better = true;
                }
            }
        }
    }
}
}

#endif
