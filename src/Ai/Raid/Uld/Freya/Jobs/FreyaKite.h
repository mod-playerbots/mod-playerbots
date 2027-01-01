/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAKITE_H
#define PLAYERBOTS_ULDFREYAKITE_H

#include "FreyaHazards.h"

namespace UldFreya
{
Unit* KitedSnaplasher(Player* bot);
Hazards KiteRing(Player* bot, float margin = ULDUAR_FREYA_SNAPLASHER_KITE_MARGIN);
bool InKiteRing(Player* bot);
bool RunFromSnaplasher(RaidWalkAction& walk, Player* bot);
}

#endif
