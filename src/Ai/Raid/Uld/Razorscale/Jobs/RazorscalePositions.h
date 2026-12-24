/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDRAZORSCALEPOSITIONS_H
#define PLAYERBOTS_ULDRAZORSCALEPOSITIONS_H

#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldRazorscale
{
bool IsRazorscaleAtFirstLanding(Unit* boss);

bool GetRazorscaleRangedStackSpot(Player* bot, float x, float y, float radius, Position& spot);

bool IsRazorscaleFlyingAlone(PlayerbotAI* botAI);

bool IsRazorscaleLanded(PlayerbotAI* botAI);

bool IsRazorscaleArenaHoldDue(PlayerbotAI* botAI, Player* bot);

bool IsRazorscaleGroundedMoveDue(PlayerbotAI* botAI, Player* bot);
}

#endif
