/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_ULDYOGGSARONRAYLEG_H
#define PLAYERBOTS_RAID_ULDYOGGSARONRAYLEG_H

#include <algorithm>
#include <cmath>

namespace YoggSaronRayLeg
{
struct Leg
{
    float fromX = 0.0f;
    float fromY = 0.0f;
    float toX = 0.0f;
    float toY = 0.0f;
};

inline float Gap(Leg const& leg, float x, float y)
{
    float const legX = leg.toX - leg.fromX;
    float const legY = leg.toY - leg.fromY;
    float const legSquared = legX * legX + legY * legY;

    float along = 0.0f;
    if (legSquared > 0.0f)
        along = std::clamp(((x - leg.fromX) * legX + (y - leg.fromY) * legY) / legSquared, 0.0f, 1.0f);

    return std::hypot(leg.fromX + legX * along - x, leg.fromY + legY * along - y);
}

inline bool Threatens(Leg const& leg, float x, float y, float rayRadius, float legRadius)
{
    return std::hypot(leg.fromX - x, leg.fromY - y) < rayRadius || Gap(leg, x, y) < legRadius;
}
}

#endif
