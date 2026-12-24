/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONFLANK_H
#define _PLAYERBOT_SARTHARIONFLANK_H

#include "SartharionCommon.h"

namespace OsSartharion
{
bool OffSartharionFlank(Player* bot);
bool SartharionFlankStand(Player* bot, Position& stand, float back = 0.0f);
bool OffTankPileStand(Player* bot, Position& stand);
}

#endif
