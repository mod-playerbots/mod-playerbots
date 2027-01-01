/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRTARGETS_H
#define PLAYERBOTS_ULDHODIRTARGETS_H

#include "HodirCommon.h"
#include "HodirState.h"

namespace UldHodir
{
bool IsIceBlock(Unit const* unit);
void AssignOpeningBlock(HodirState& state, Player* bot);
void RankBreakers(HodirState& state, Player* bot);

bool PicksTargets(Player* bot);
bool AttackFightTarget(RaidTankAction& act, Player* bot);
bool VetoAoeOnIce(Player* bot, Action* action, RaidSplashCache& splash);
}

#endif
