/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LastMovementValue.h"
#include "Timer.h"

LastMovement::LastMovement() { clear(); }

LastMovement::LastMovement(LastMovement const& other)
    : taxiNodes(other.taxiNodes),
      taxiMaster(other.taxiMaster),
      lastAreaTrigger(other.lastAreaTrigger),
      lastFlee(other.lastFlee)
{
    lastMoveShort = other.lastMoveShort;
    nextTeleport = other.nextTeleport;
    FollowHoldUntil = other.FollowHoldUntil;
    lastPath = other.lastPath;
    priority = other.priority;
    msTime = other.msTime;
    holdStartMs = other.holdStartMs;
    holdDurationMs = other.holdDurationMs;
    lastTransportEntry = other.lastTransportEntry;
    lastCompletedTransportEntry = other.lastCompletedTransportEntry;
    rideBoardedAt = other.rideBoardedAt;
    rideSettled = other.rideSettled;
    flightRefusedUntil = other.flightRefusedUntil;
}

void LastMovement::clear()
{
    lastMoveShort = WorldPosition();
    lastPath.clear();
    lastAreaTrigger = 0;
    lastFlee = 0;
    nextTeleport = 0;
    msTime = 0;
    priority = MovementPriority::MOVEMENT_NORMAL;
    holdStartMs = 0;
    holdDurationMs = 0;
    lastTransportEntry = 0;
    lastCompletedTransportEntry = 0;
}

void LastMovement::Set([[maybe_unused]] Unit* follow)
{
    // The function ignores `follow`. Callers use this overload for a soft reset. It clears the short
    // position, the path and the hold, and the Set call below resets msTime and priority.
    Set(0, 0.0f, 0.0f, 0.0f, 0.0f);
    SetHold(0);
    setShort(WorldPosition());
    setPath(TravelPath());
}

// A move that outranks an active hold ends the hold. Otherwise, Set would give the hold that move's
// priority, and the hold would refuse every later move at that priority until it ended.
void LastMovement::Set(uint32 mapId, float x, float y, float z, float ori, MovementPriority pri)
{
    if (IsHoldActive() && pri > priority)
        holdDurationMs = 0;

    lastMoveShort = WorldPosition(mapId, x, y, z, ori);
    msTime = getMSTime();
    priority = pri;
}

void LastMovement::SetHold(uint32 durationMs, MovementPriority pri)
{
    holdStartMs = getMSTime();
    holdDurationMs = durationMs;
    if (durationMs)
        priority = pri;
}

bool LastMovement::IsHoldActive() const
{
    return holdDurationMs && getMSTime() - holdStartMs < holdDurationMs;
}

void LastMovement::setShort(WorldPosition point)
{
    lastMoveShort = point;
}

void LastMovement::setPath(TravelPath path) { lastPath = path; }
