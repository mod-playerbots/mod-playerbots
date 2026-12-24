/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRSOAK_H
#define PLAYERBOTS_TOCTWINVALKYRSOAK_H

#include "Position.h"
#include "TwinValkyrCommon.h"

namespace ToCTwinValkyr
{
struct TwinValkyrState;

void PlanSoaks(TwinValkyrState& state, Player* bot);
bool TwinSoakSpot(Player* bot, Position& spot);
bool TwinValkyrSoakWalkDue(PlayerbotAI* botAI, Position& spot);
}

#endif
