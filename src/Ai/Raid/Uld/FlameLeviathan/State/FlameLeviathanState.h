/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANSTATE_H
#define PLAYERBOTS_ULDFLAMELEVIATHANSTATE_H

#include "FlameLeviathanCommon.h"
#include "Timer.h"
#include <unordered_map>

namespace UldFlameLeviathan
{
struct FlameLeviathanFlight
{
    uint32 castMs = 0;
    uint32 flightMs = 0;

    bool Flying() const { return getMSTimeDiff(castMs, getMSTime()) < flightMs; }
};

struct FlameLeviathanBarrels
{
    std::vector<uint32> inFlight;
    uint32 leadMs = ULDUAR_FL_PYRITE_FLIGHT_MS;
    uint8 lastStacks = 0;
    int32 lastDurationMs = 0;
};

struct FlameLeviathanMine
{
    FlameLeviathanBarrels barrels;

    std::optional<Position> issued;
    bool parked = false;
    int32 kiteNode = -1;
    int32 kiteStep = 0;
    int8 detourSide = 0;
    uint32 detourSideMs = 0;
    Position detourGoal;
    std::optional<Position> dodgeGoal;
    bool turning = false;
    uint32 turnMs = 0;

    std::unordered_map<ObjectGuid, FlameLeviathanFlight> rockets;
    uint32 catapultSinceMs = 0;
    uint32 turnWaitMs = 0;
    ObjectGuid grabbedCrate;
    uint32 grabMs = 0;
    uint32 grabFlightMs = 0;
    uint32 crateYieldMs = 0;
};

struct FlameLeviathanSends
{
    uint32 count = 0;
    uint32 last = 0;
};

struct FlameLeviathanStand
{
    Position goal;
    bool driving = false;
};

struct FlameLeviathanPull
{
    uint32 ventStartMs = 0;
    bool ventChanneling = false;
    std::vector<ObjectGuid> siegeOrder;
    std::vector<ObjectGuid> furyReticles;
    std::unordered_map<ObjectGuid, uint32> furyStunnedMs;
    std::unordered_map<ObjectGuid, uint32> claimMs;
    std::unordered_map<ObjectGuid, FlameLeviathanSends> catapultSends;
    uint32 catapultSendSeq = 0;
    std::unordered_map<ObjectGuid, uint32> pickupMs;
    std::unordered_map<ObjectGuid, FlameLeviathanFlight> crateFlights;
    bool shutdownSoon = false;
    uint32 riders = 0;
    uint32 catapultOpenMs = 0;
    std::unordered_map<ObjectGuid, uint32> gunOpenMs;
    std::unordered_map<ObjectGuid, FlameLeviathanStand> stands;
};

struct FlameLeviathanState
{
    FlameLeviathanPull pull;

    ObjectGuid ventClaimedBy{};
    ObjectGuid pursuedVehicle{};
    ObjectGuid ramTarget{};
    ObjectGuid ventReserve{};
    GuidUnorderedSet furyArmed;
    std::unordered_map<ObjectGuid, ObjectGuid> origin;
    GuidUnorderedSet seatClaims;
    std::unordered_map<ObjectGuid, ObjectGuid> pickup;
    std::unordered_map<ObjectGuid, ObjectGuid> ferry;
    GuidUnorderedSet drop;
    GuidUnorderedSet yielded;
    GuidUnorderedSet cratesTaken;
    bool shutdown{};
    uint32 catapultSlots{};

    std::unordered_map<ObjectGuid, Seat> plan;
    uint32 planMs = 0;
    std::unordered_map<ObjectGuid, FlameLeviathanMine> mine;
    uint32 scanMs = 0;
};

FlameLeviathanState const* StateOf(Player* member);
FlameLeviathanMine& Mine(Player* bot);
void TickFlameLeviathan(PlayerbotAI* botAI);
void ClaimVentChannel(Player* bot);
void ClaimSeat(Player* bot, Unit* demolisher);
void TakeCrate(Player* bot, Unit* demolisher, Unit* crate, uint32 flightMs);
}

#endif
