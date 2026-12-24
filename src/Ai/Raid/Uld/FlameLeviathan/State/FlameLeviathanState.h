/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANSTATE_H
#define PLAYERBOTS_ULDFLAMELEVIATHANSTATE_H

#include <unordered_map>
#include <vector>

#include "FlameLeviathanCommon.h"
#include "ObjectGuid.h"

namespace UldFlameLeviathan
{
struct FlameLeviathanState
{
    ObjectGuid ventClaimedBy{};

    ObjectGuid pursuedVehicle{};

    ObjectGuid ramTarget{};

    uint32 ventStartMs = 0;
    bool ventChanneling = false;

    std::unordered_map<ObjectGuid, bool> frozen;

    ObjectGuid ventReserve{};

    std::vector<ObjectGuid> siegeOrder;

    std::vector<ObjectGuid> furyReticles;
    std::unordered_map<ObjectGuid, uint32> furyStunnedMs;
    GuidUnorderedSet furyArmed;

    std::unordered_map<ObjectGuid, ObjectGuid> origin;
    std::unordered_map<ObjectGuid, ObjectGuid> gunSeats;
    GuidUnorderedSet seatClaims;
    std::unordered_map<ObjectGuid, uint32> claimMs;
    std::unordered_map<ObjectGuid, uint32> catapultSends;
    std::unordered_map<ObjectGuid, uint32> catapultLastSend;
    uint32 catapultSendSeq = 0;
    std::unordered_map<ObjectGuid, ObjectGuid> pickup;
    std::unordered_map<ObjectGuid, uint32> pickupMs;
    std::unordered_map<ObjectGuid, ObjectGuid> ferry;
    GuidUnorderedSet drop;
    GuidUnorderedSet yielded;
    GuidUnorderedSet cratesTaken;
    bool shutdown{};
    bool shutdownSoon = false;
    uint32 riders = 0;

    std::unordered_map<ObjectGuid, FlameLeviathanSeat> plan;
    uint32 planMs = 0;

    uint32 scanMs = 0;
};

FlameLeviathanState const* FlameLeviathanStateOf(Player* bot);
void FlameLeviathanTick(PlayerbotAI* botAI);
void FlameLeviathanClaimVentChannel(Player* bot);
void FlameLeviathanClaimSeat(Player* bot, Unit* demolisher);
void FlameLeviathanTakeCrate(Player* bot, Unit* crate);
}

#endif
