/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMARENA_H
#define PLAYERBOTS_ULDTHORIMARENA_H

#include "Position.h"
#include "ThorimCommon.h"

class Player;
class PlayerbotAI;

namespace UldThorim
{
bool ThorimArenaLeashBreached(PlayerbotAI* botAI, Player* bot);
bool GetThorimArenaAnchor(PlayerbotAI* botAI, Player* bot, Position& out);
bool ThorimArenaAnchorNeedsMove(PlayerbotAI* botAI, Player* bot, Position const& spot);
bool ThorimArenaAnchorSettled(PlayerbotAI* botAI, Player* bot);
bool ThorimChargedOrbEscape(PlayerbotAI* botAI, Player* bot, Position& out);
bool ThorimFleeClimbsRim(PlayerbotAI* botAI, Player* bot);
bool ThorimRimDrop(PlayerbotAI* botAI, Player* bot, Position& out);

bool IsThorimArenaWalkDue(PlayerbotAI* botAI, Player* bot);
}

#endif
