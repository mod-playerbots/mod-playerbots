/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCGORMOKSTATE_H
#define PLAYERBOTS_TOCGORMOKSTATE_H

#include <vector>

#include "GormokCommon.h"
#include "ObjectGuid.h"

namespace ToCNorthrendBeasts
{
struct FireBomb
{
    ObjectGuid guid;
    uint32 impactAgeMs = 0;
    uint32 firstSeenMs = 0;
};

struct FireBombCache
{
    uint32 scanMs = 0;
    bool scanned = false;
    uint32 readMs = 0;
    bool read = false;
    std::vector<FireBomb> bombs;
};

struct ImpaleResetState
{
    uint32 memoMs = 0;
    bool memoValid = false;
    ObjectGuid target;
    ObjectGuid caster;
    uint32 dealtMs = 0;
};

FireBombCache const* FireBombsOf(PlayerbotAI* botAI, Map*& map);
ImpaleResetState const* ImpaleResetOf(PlayerbotAI* botAI, Map*& map);
void TickGormok(PlayerbotAI* botAI);
}

#endif
