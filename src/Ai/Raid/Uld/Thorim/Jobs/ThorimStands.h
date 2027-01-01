/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMSTANDS_H
#define PLAYERBOTS_ULDTHORIMSTANDS_H

#include "ThorimCommon.h"

namespace UldThorim
{
ThorimPhase2Role GetThorimPhase2Role(Player* bot);
Spot ThorimPhase2Spot(Player* bot, ThorimPhase2Role role);
Spot ThorimPhase2Walk(Player* bot);
bool IsThorimSifBlizzardDue(Player* bot);
void ThorimReleaseStalledWalk(Player* bot);
void ThorimReleaseRetargetedWalk(Player* bot, Position const& target);

bool WalkToPhase2Spot(RaidWalkAction& self, Player* bot);
RowAction LeaveThorimBlizzard();
}

#endif
