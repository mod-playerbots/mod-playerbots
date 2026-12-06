/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRSTATE_H
#define PLAYERBOTS_ULDHODIRSTATE_H

#include <ctime>
#include <optional>
#include <unordered_map>

#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"

class Player;
class PlayerbotAI;

namespace UldHodir
{
struct HodirStarlightLatch
{
    Position zone;
    Position stand;
    uint32 rejectedSince = 0;
};

struct HodirFireLatch
{
    ObjectGuid fire;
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

struct HodirTankDefensiveLatch
{
    uint32 victimSince = 0;
    time_t spentWindow = 0;
};

struct HodirMine
{
    HodirTankDefensiveLatch tankDefensive;
    ObjectGuid shelter;
    std::optional<HodirStarlightLatch> starlight;
    std::optional<HodirFireLatch> fireStand;
    std::optional<HodirShedHopLatch> shedHop;
};

struct HodirState
{
    std::unordered_map<ObjectGuid, HodirStormRally> stormRally;
    std::unordered_map<ObjectGuid, time_t> stormLanding;
    std::unordered_map<ObjectGuid, HodirStormReceiver> stormReceiver;

    std::unordered_map<ObjectGuid, Position> blockRank;

    HodirHoldLatch hold;

    std::unordered_map<ObjectGuid, HodirMine> mine;
};

HodirState const* HodirStateOf(Player* bot);
HodirMine& Mine(Player* self);
HodirMine const* MineOf(Player* self);
void NoteHodirTankDefensive(PlayerbotAI* botAI, Player* bot);
void NoteHodirShedHop(Player* bot, Position const& to);
void ReleaseHodirShedHop(Player* bot);
void TickHodirEncounter(PlayerbotAI* botAI);
void ResetHodirEncounter(PlayerbotAI* botAI);
}

#endif
