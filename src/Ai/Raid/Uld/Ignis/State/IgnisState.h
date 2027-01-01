/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISSTATE_H
#define PLAYERBOTS_ULDIGNISSTATE_H

#include "Define.h"
#include "ObjectGuid.h"
#include <unordered_map>

class Player;
class PlayerbotAI;

namespace UldIgnis
{
struct IgnisArc
{
    uint8 slot = 0;
    bool scorchUp = false;
};

struct IgnisState
{
    std::unordered_map<ObjectGuid, ObjectGuid> driven;
    IgnisArc arc;
    uint32 refreshMs = 0;
};

IgnisState const* StateOf(Player* bot);
void TickIgnis(PlayerbotAI* botAI);
}

#endif
