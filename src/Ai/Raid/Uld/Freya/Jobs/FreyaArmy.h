/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAARMY_H
#define PLAYERBOTS_ULDFREYAARMY_H

#include "FreyaCommon.h"

namespace UldFreya
{
std::vector<Unit*> GhoulsOf(Player* owner);
void UpdateGhoulMark(FreyaArmyState& army, Player* bot);

bool ReservesArmyRunes(Player* bot);
bool OffArmyCamp(Player* bot);
bool WalkToArmyCamp(RaidWalkAction& walk, Player* bot);
Unit* ArmyToCast(Player* bot);
}

#endif
