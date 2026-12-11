/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002STATE_H
#define PLAYERBOTS_ULDXT002STATE_H

#include "Define.h"
#include "ObjectGuid.h"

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

struct XT002State
{
    XT002BuffTankState buffTank;
    GuidUnorderedSet braked;
    GuidUnorderedSet homeWalk;
    XT002BombHealState bombHeal;
    uint32 refreshMs = 0;
};

XT002State const* XT002StateOf(Player* bot);
void SetXT002Braked(Player* bot, bool braked);
void SetXT002HomeWalk(Player* bot, bool walking);
void TickXT002(PlayerbotAI* botAI);
}

#endif
