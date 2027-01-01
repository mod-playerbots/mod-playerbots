/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDRAZORSCALEPOSITIONS_H
#define PLAYERBOTS_ULDRAZORSCALEPOSITIONS_H

#include "RazorscaleCommon.h"

namespace UldRazorscale
{
bool ArenaHoldDue(Player* bot);
bool HoldArena(RazorscaleHold& act, Player* bot);
bool GroundedMoveDue(Player* bot);
bool TakeGround(RazorscaleHold& act, Player* bot);
}

#endif
