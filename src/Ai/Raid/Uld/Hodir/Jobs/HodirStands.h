/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRSTANDS_H
#define PLAYERBOTS_ULDHODIRSTANDS_H

#include "Position.h"

class Player;
class PlayerbotAI;

namespace UldHodir
{
bool GetHodirAnchor(PlayerbotAI* botAI, Player* bot, Position& out, float& tolerance);

bool GetHodirDodgePreference(PlayerbotAI* botAI, Player* bot, Position& out);

bool IsHodirStandWalkDue(PlayerbotAI* botAI, Player* bot);
Position FindHodirRangedSpot(PlayerbotAI* botAI, Player* bot);
}

#endif
