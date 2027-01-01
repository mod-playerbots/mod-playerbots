/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAREACH_H
#define PLAYERBOTS_ULDFREYAREACH_H

#include "FreyaCommon.h"

namespace UldFreya
{
bool RoundPoolsDue(Player* bot);
bool GoRoundPools(RaidWalkAction& walk, Player* bot);

bool VetoReachThroughPool(Player* bot, Action* action, RaidSplashCache& cache);
bool BehindEndsInBeam(Player* bot);
bool BehindLeavesCover(Player* bot);
}

#endif
