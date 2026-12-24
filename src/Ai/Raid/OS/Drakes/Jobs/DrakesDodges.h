/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESDODGES_H
#define _PLAYERBOT_DRAKESDODGES_H

#include "DrakesCommon.h"

namespace OsDrakes
{
bool NeedsDrakeFissureDodge(Player* bot);
Position DrakeFissureEscape(Player* bot);

bool InDrakeBreathCone(Player* bot, Unit* drake);
}

#endif
