/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISSTATE_H
#define PLAYERBOTS_ULDIGNISSTATE_H

#include <unordered_map>

#include "Define.h"
#include "ObjectGuid.h"

class Player;
class PlayerbotAI;

namespace UldIgnis
{
struct IgnisTankArcState
{
    uint8 slot = 0;
    bool scorchUp = false;
};

struct IgnisState
{
    std::unordered_map<ObjectGuid, ObjectGuid> driven;
    IgnisTankArcState arc;
    uint32 refreshMs = 0;
};

IgnisState const* IgnisStateOf(Player* bot);
void TickIgnis(PlayerbotAI* botAI);
}

#endif
