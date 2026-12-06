/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDKOLOGARNRUBBLE_H
#define PLAYERBOTS_ULDKOLOGARNRUBBLE_H

#include "KologarnCommon.h"
#include "Position.h"

namespace UldKologarn
{
Unit* GetKologarnLooseRubble(PlayerbotAI* botAI, Player* bot);

Position GetKologarnRubbleHoldSpot(PlayerbotAI* botAI, Unit* rubble);

bool IsKologarnRubbleTankDue(PlayerbotAI* botAI, Player* bot);
bool IsKologarnRubbleSlowdownDue(PlayerbotAI* botAI, Player* bot);
}

#endif
