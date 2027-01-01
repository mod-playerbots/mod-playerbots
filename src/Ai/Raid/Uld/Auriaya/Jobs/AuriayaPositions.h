/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDAURIAYAPOSITIONS_H
#define PLAYERBOTS_ULDAURIAYAPOSITIONS_H

#include "AuriayaCommon.h"

namespace UldAuriaya
{
bool NearHerRoom(Player* bot);

bool BelowFloor(Player* bot);
bool ReturnToFloor(Player* bot);
bool VetoReachBelowFloor(Player* bot, Action* action, RaidSplashCache& splash);

bool InPool(Player* bot);
std::optional<Stand> PoolEscape(Player* bot);
bool HasNobodyToTurn(Player* bot);
bool BehindMeetsPool(Player* bot);

std::optional<Stand> AnchorWalk(Player* bot);
}

#endif
