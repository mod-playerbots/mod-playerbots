/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRVORTEX_H
#define PLAYERBOTS_TOCTWINVALKYRVORTEX_H

#include "TwinValkyrCommon.h"

struct RaidPredictedHit;

namespace ToCTwinValkyr
{
struct TwinValkyrState;

bool VortexWalkFits(PlayerbotAI* botAI, TwinValkyrState const& state, float walk);

bool GetTwinVortexHit(PlayerbotAI* botAI, RaidPredictedHit& hit);
}

#endif
