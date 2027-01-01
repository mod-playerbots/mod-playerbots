/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAHEALING_H
#define PLAYERBOTS_ULDFREYAHEALING_H

#include "FreyaCommon.h"

namespace UldFreya
{
bool IsTankHealer(Player* bot);
void UpdateTankHeal(FreyaTankHealState& heal, Player* bot);
Player* TankToHeal(Player* bot);
Player* TankOutOfHealReach(Player* bot);
bool WalkToTank(RaidWalkAction& walk, Player* bot);
}

#endif
