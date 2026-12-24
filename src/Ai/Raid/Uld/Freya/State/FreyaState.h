/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYASTATE_H
#define PLAYERBOTS_ULDFREYASTATE_H

#include "Define.h"
#include "ObjectGuid.h"

#include <unordered_map>

class PlayerbotAI;

namespace UldFreya
{
struct FreyaArmyState
{
    uint32 ghoulMark = 0;
    uint32 scanMs = 0;
};

struct FreyaTankHealState
{
    std::unordered_map<ObjectGuid, uint32> lasherMs;
    std::unordered_map<ObjectGuid, ObjectGuid> healers;
    uint32 scanMs = 0;
};

FreyaArmyState const* FreyaArmyStateOf(PlayerbotAI* botAI);

FreyaTankHealState const* FreyaTankHealStateOf(PlayerbotAI* botAI);

void TickFreya(PlayerbotAI* botAI);
}

#endif
