/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirWalk.h"
#include "LastMovementValue.h"
#include <algorithm>

namespace UldHodir
{
void ReleaseWalkElsewhere(RaidWalkAction& act, Position const& dest)
{
    LastMovement& last = act.Booked();
    if (last.msTime && last.priority <= MovementPriority::MOVEMENT_COMBAT &&
        last.lastMoveShort.GetExactDist2d(&dest) > ULDUAR_HODIR_STORM_CLOUD_COLLECT_PARK)
        last.clear();
}

HodirLeg LegTo(Player* bot, Position const& dest) { return {dest, bot->GetExactDist2d(&dest)}; }

bool KeepsLeg(Player* bot, HodirLeg& leg)
{
    float const remaining = bot->GetExactDist2d(&leg.dest);
    if (IsEmptyPosition(leg.dest) || remaining > leg.dist + ULDUAR_HODIR_DODGE_SLIP)
        return false;

    leg.dist = std::min(leg.dist, remaining);
    return true;
}
}
