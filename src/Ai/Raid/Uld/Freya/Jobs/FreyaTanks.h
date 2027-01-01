/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYATANKS_H
#define PLAYERBOTS_ULDFREYATANKS_H

#include "FreyaCommon.h"

namespace UldFreya
{
bool HoldsAdds(Player* bot);
RowAction HoldAdds();

bool WaitsForBoss(Player* bot);
bool FreyaOffAnchor(Player* bot);
bool BringFreyaBack(RaidWalkAction& walk, Player* bot);

bool Redirects(Player* bot);
bool RedirectThreat(Player* bot);
}

#endif
