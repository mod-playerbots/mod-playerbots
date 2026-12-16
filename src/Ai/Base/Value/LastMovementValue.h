/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_LASTMOVEMENTVALUE_H
#define PLAYERBOTS_LASTMOVEMENTVALUE_H

#include "ObjectGuid.h"
#include "TravelNode.h"
#include "Value.h"

class PlayerbotAI;
class Unit;

// High priority movement can override the previous low priority one
enum class MovementPriority
{
    MOVEMENT_IDLE,
    MOVEMENT_WANDER,
    MOVEMENT_NORMAL,
    MOVEMENT_COMBAT,
    MOVEMENT_FORCED
};

class LastMovement
{
public:
    LastMovement();
    LastMovement(LastMovement const& other);

    LastMovement& operator=(LastMovement const& other)
    {
        taxiNodes = other.taxiNodes;
        taxiMaster = other.taxiMaster;
        lastAreaTrigger = other.lastAreaTrigger;
        lastMoveShort = other.lastMoveShort;
        lastPath = other.lastPath;
        nextTeleport = other.nextTeleport;
        priority = other.priority;
        msTime = other.msTime;
        holdStartMs = other.holdStartMs;
        holdDurationMs = other.holdDurationMs;
        lastTransportEntry = other.lastTransportEntry;
        lastCompletedTransportEntry = other.lastCompletedTransportEntry;
        rideBoardedAt = other.rideBoardedAt;
        rideSettled = other.rideSettled;
        flightRefusedUntil = other.flightRefusedUntil;
        return *this;
    };

    void clear();

    void Set(Unit* follow);
    void Set(uint32 mapId, float x, float y, float z, float ori,
             MovementPriority priority = MovementPriority::MOVEMENT_NORMAL);
    // SetHold is separate from Set. Thus a bot can hold its position and keep its last movement information.
    void SetHold(uint32 durationMs, MovementPriority priority = MovementPriority::MOVEMENT_NORMAL);
    bool IsHoldActive() const;

    void setShort(WorldPosition point);
    void setPath(TravelPath path);

    std::vector<uint32> taxiNodes;
    ObjectGuid taxiMaster;
    uint32 lastAreaTrigger;
    time_t lastFlee;
    WorldPosition lastMoveShort;
    uint32 msTime;
    MovementPriority priority;
    uint32 holdStartMs{0};
    uint32 holdDurationMs{0};
    TravelPath lastPath;
    time_t nextTeleport;
    // The entry of the transport that the bot rides during the journey. RideTransport controls the ride
    // while the bot is on it. WaitForTransport clears the entry when the bot leaves the transport. 0 = none.
    uint32 lastTransportEntry{0};
    // The entry of the last transport whose ride ended (the bot left it, or RideTransport completed the disembark).
    // The proactive board wait skips this entry. Thus the bot does not board again the ship that it
    // left when route points on the arrival side come into range. The value stays until the next ride
    // completes. A round trip on the same ship in one order is a known limit.
    uint32 lastCompletedTransportEntry{0};
    WorldPosition rideBoardedAt;
    bool rideSettled{false};
    time_t flightRefusedUntil{0};
};

class LastMovementValue : public ManualSetValue<LastMovement&>
{
public:
    LastMovementValue(PlayerbotAI* botAI) : ManualSetValue<LastMovement&>(botAI, data) {}

private:
    LastMovement data = LastMovement();
};

class StayTimeValue : public ManualSetValue<time_t>
{
public:
    StayTimeValue(PlayerbotAI* botAI) : ManualSetValue<time_t>(botAI, 0) {}
};

#endif
