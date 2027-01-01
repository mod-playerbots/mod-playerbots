/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRSTATE_H
#define PLAYERBOTS_ULDHODIRSTATE_H

#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <ctime>
#include <optional>
#include <unordered_map>
#include <unordered_set>

class Player;
class PlayerbotAI;

namespace UldHodir
{
struct HodirLeg
{
    Position dest;
    float dist = 0.0f;
};

struct HodirBuffLatch
{
    ObjectGuid fire;
    Position at;
    Position stand;
    uint32 rejectedSince = 0;
};

struct HodirStormRally
{
    time_t applied = 0;
    Position rally;
};

struct HodirStormReceiver
{
    ObjectGuid carrier;
    time_t applied = 0;
};

struct HodirHoldLatch
{
    bool set = false;
    ObjectGuid fire;
    Position point;
    float bearing = 0.0f;
    uint32 offSince = 0;
};

struct HodirShedHopLatch
{
    Position home;
    float axis = 0.0f;
    Position to;
};

struct HodirMine
{
    uint32 victimSince = 0;
    time_t spentWindow = 0;
    ObjectGuid shelter;
    std::optional<Position> stage;
    std::optional<HodirBuffLatch> starlight;
    std::optional<HodirBuffLatch> fireStand;
    HodirLeg dodge;
    HodirLeg stepOut;
    bool shedding = false;
    HodirLeg shedLeg;
    std::optional<HodirShedHopLatch> shedHop;
};

struct HodirState
{
    uint32 stormReadTick = 0;
    std::unordered_map<ObjectGuid, HodirStormRally> stormRally;
    std::unordered_map<ObjectGuid, HodirStormReceiver> stormReceiver;
    std::optional<std::unordered_set<ObjectGuid>> openingBlocks;
    std::unordered_map<ObjectGuid, ObjectGuid> openingBreaker;
    std::unordered_map<ObjectGuid, Position> blockRank;
    HodirHoldLatch hold;
    std::unordered_map<ObjectGuid, HodirMine> mine;
};

HodirState const& StateOf(Player* bot);
HodirMine& Mine(Player* bot);
void TickHodirEncounter(PlayerbotAI* botAI);
void ResetHodirEncounter(PlayerbotAI* botAI);
}

#endif
