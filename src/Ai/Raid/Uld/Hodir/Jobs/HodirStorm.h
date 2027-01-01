/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRSTORM_H
#define PLAYERBOTS_ULDHODIRSTORM_H

#include "HodirWalk.h"

namespace UldHodir
{
void LatchStormReceivers(HodirState& state, Player* bot);
void PushStormRallyOutOfReach(HodirState& state, Player* bot);

bool StormCloudSpreadDue(Player* bot);
bool CarryStormCloud(RaidWalkAction& act, Player* bot);

std::optional<HodirStormGather> const& StormGatherOf(Player* bot);
bool StormGatherDue(Player* bot);
bool WalkToStormGather(RaidWalkAction& act, Player* bot);
bool StormGatherHeld(Player* bot);
bool VetoCastPastGather(Player* bot, Action* action, RaidSplashCache& splash);
}

#endif
