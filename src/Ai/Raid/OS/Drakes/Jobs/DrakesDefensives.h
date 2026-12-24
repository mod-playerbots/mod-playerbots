/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESDEFENSIVES_H
#define _PLAYERBOT_DRAKESDEFENSIVES_H

#include "DrakesCommon.h"

namespace OsDrakes
{
bool DrakeTankCooldownWindowOpen(Player* bot, SoloDrake drake);

void CallHumanDrakeTanks(Player* sender, SoloDrake drake);
}

#endif
