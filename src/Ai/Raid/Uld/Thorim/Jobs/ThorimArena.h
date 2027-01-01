/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMARENA_H
#define PLAYERBOTS_ULDTHORIMARENA_H

#include "ThorimCommon.h"

namespace UldThorim
{
bool ThorimArenaLeashBreached(Player* bot);
bool ThorimArenaAnchorSettled(Player* bot);
Spot ThorimArenaWalk(Player* bot);
Spot ThorimChargedOrbEscape(Player* bot);
bool ThorimOrbReachHeld(Player* bot);
bool ThorimOrbBehindHeld(Player* bot);
Spot ThorimOrbEdgeWalk(Player* bot);
bool ThorimFleeClimbsRim(Player* bot);
Spot ThorimRimDrop(Player* bot);
bool ThorimFellThroughFloor(Player* bot);

bool WalkToArenaAnchor(RaidWalkAction& self, Player* bot);
bool ReturnToArena(RaidWalkAction& self, Player* bot);
bool LeaveOrbField(RaidWalkAction& self, Player* bot);
bool WalkToOrbEdge(RaidWalkAction& self, Player* bot);
bool DropFromRim(RaidWalkAction& self, Player* bot);
bool ReturnToLeader(Player* bot);
}

#endif
