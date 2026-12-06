/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONSTATE_H
#define PLAYERBOTS_ULDMIMIRONSTATE_H

#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "MimironCommon.h"
#include "ObjectGuid.h"
#include "Position.h"

namespace UldMimiron
{
struct MimironTickState
{
    uint32 scanMs = 0;
};

struct MimironFightState
{
    bool tankDragReady = false;
    uint32 tankHoldStartedMs = 0;

    uint8 stackAnchor = 0;
    uint32 stackPickedMs = 0;
    uint32 stackScanMs = 0;

    float campTurn = 0.0f;
    uint32 campTurnScanMs = 0;
    uint32 campTurnRaisedMs = 0;

    ObjectGuid plasmaClaimedBy;
    uint32 plasmaWindowMs = 0;

    std::unordered_set<ObjectGuid> coreCorpses;

    uint32 coreSpentMs = 0;
    ObjectGuid playerCoreCarrier;

    std::vector<ObjectGuid> keptFireBots;
    std::vector<ObjectGuid> culledFireBots;
    uint32 fireBotScanMs = 0;

    float wedgeBearing = 0.0f;
    uint32 wedgeAimedMs = 0;
    uint32 wedgeSettledAimMs = 0;

    uint32 shiftFocusEntry = 0;
    float shiftX = 0.0f;
    float shiftY = 0.0f;

    Position tankSpot;
    uint32 tankSpotPickedMs = 0;
    uint32 tankSpotScanMs = 0;
};

struct MimironHandoverState
{
    MimironHandoverStep step{};
    uint32 scanMs = 0;

    bool picked = false;
    float bearing = 0.0f;

    MimironPocketHandover pocketHandover = MimironPocketHandover::None;
    bool pocketPicked = false;
    bool pocketWalkIn = false;
    Position pocket;

    ObjectGuid::LowType seedCounter = 0;
    uint32 seedSeenMs = 0;
    bool seedsUp = false;
};

struct MimironMine
{
    uint32 fireDodgeMs = 0;
    uint32 flamesBookingMs = 0;
};

struct MimironState
{
    MimironTickState tick;
    MimironFightState fight;
    MimironHandoverState handover;
    std::unordered_map<ObjectGuid, MimironMine> mine;
};

MimironState const* MimironStateOf(Player* bot);
MimironMine const* MineOf(Player* self);

bool ClaimMimironPlasmaWindow(Player* bot);
void NoteMimironCoreCorpse(Player* bot, ObjectGuid corpse);
void NoteMimironCoreSpent(Player* bot);
void NoteMimironFireDodge(Player* bot);
void NoteMimironFlamesBooking(Player* bot, uint32 bookedMs);

bool MimironTick(PlayerbotAI* botAI);
}

#endif
