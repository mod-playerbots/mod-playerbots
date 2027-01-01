/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMTARGETS_H
#define PLAYERBOTS_ULDTHORIMTARGETS_H

#include "ThorimCommon.h"
#include <vector>

namespace UldThorim
{
std::vector<Unit*> ThorimMobsInReach(Player* bot);
bool ThorimSifBlizzardNear(Player* bot);
bool ThorimHasDpsTarget(Player* bot);
bool IsThorimDpsPriorityDue(Player* bot);
bool AttackDpsPick(RaidTankAction& self, Player* bot);
}

#endif
