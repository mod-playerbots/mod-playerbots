/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002STATE_H
#define PLAYERBOTS_ULDXT002STATE_H

#include "Define.h"
#include "ObjectGuid.h"
#include "RaidGeometry.h"
#include <unordered_map>

class Player;
class PlayerbotAI;

namespace UldXT002
{
struct XT002BuffTankState
{
    ObjectGuid tank{};
    ObjectGuid candidate;
    uint32 candidateSinceMs = 0;
    uint32 lastAskedMs = 0;
};

struct XT002BombHealState
{
    std::unordered_map<ObjectGuid, ObjectGuid> healers;
    GuidUnorderedSet inReach;
};

struct XT002Mine
{
    bool parked = false;
    uint32 bombSeenMs = 0;
    uint32 homePullRefusedMs = 0;
    RaidRows::Point leg;
    uint32 legBookedMs = 0;
    uint32 clearBookedMs = 0;
};

struct XT002State
{
    XT002BuffTankState buffTank;
    GuidUnorderedSet braked;
    GuidUnorderedSet homeWalk;
    XT002BombHealState bombHeal;
    std::unordered_map<ObjectGuid, XT002Mine> mine;
    uint32 refreshMs = 0;
};

using XT002Latch = GuidUnorderedSet XT002State::*;

XT002State const* StateOf(Player* bot);
XT002Mine& MineOf(Player* bot);
bool Latched(Player* bot, XT002Latch latch);
bool Relatch(Player* bot, XT002Latch latch, bool on);
void TickXT002(PlayerbotAI* botAI);
}

#endif
