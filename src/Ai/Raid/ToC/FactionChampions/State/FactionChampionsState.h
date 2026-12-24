/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSSTATE_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSSTATE_H

#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "FactionChampionsCommon.h"
#include "FactionChampionsGripChain.h"
#include "ObjectGuid.h"
#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
struct Champion
{
    ObjectGuid guid;
    uint32 entry = 0;
    uint8 rank = NOT_A_CHAMPION;
    bool inCombat = false;
    bool touchable = false;
    float healthPct = 0.0f;
    uint32 ccAura = 0;
    bool disarmed = false;
    float x = 0.0f;
    float y = 0.0f;
    bool healer = false;
    bool pulled = false;
    bool escapee = false;
    bool covered = false;
    bool iced = false;
    float packDist = 0.0f;
};

struct TrackPoint
{
    uint32 ms = 0;
    float x = 0.0f;
    float y = 0.0f;
};

struct CcDuty
{
    ObjectGuid target;
    uint32 spellId = 0;
    uint32 sinceMs = 0;
    bool walk = false;
};

struct FactionChampionsState
{
    ObjectGuid killTarget{};
    ObjectGuid danger{};

    uint32 memoMs = 0;
    bool memoValid = false;
    bool live = false;
    uint32 liveSinceMs = 0;
    Position packAnchor;
    Position packCentre;
    std::vector<Champion> champions;
    ObjectGuid suspended;
    ObjectGuid skulled;
    ObjectGuid outOnce;
    std::unordered_map<ObjectGuid, std::vector<TrackPoint>> tracks;
    std::unordered_set<ObjectGuid> gripped;
    std::unordered_map<ObjectGuid, CcDuty> ccDuties;
    std::unordered_map<ObjectGuid, ObjectGuid> ice;
};

struct GripChainState
{
    ObjectGuid target{};
    FactionChampionsGripChain::Chain turns;
    std::unordered_map<ObjectGuid, uint32> posts;
    ObjectGuid lastTarget;
    uint32 lastLinkMs = 0;
    uint32 tickMs = 0;
    bool ticked = false;
};

FactionChampionsState const* ChampionsOf(Player* bot);
GripChainState const* ChainOf(Player* bot);
bool FactionChampionsRequestChain(PlayerbotAI* botAI, Player* requester);
void FactionChampionsTrackChainGrip(PlayerbotAI* botAI, Unit* target);
void TickFactionChampions(PlayerbotAI* botAI);
void FactionChampionsTakePullRequest(PlayerbotAI* botAI);
}

#endif
