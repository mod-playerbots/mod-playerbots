/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONPORTALS_H
#define PLAYERBOTS_YOGGSARONPORTALS_H

#include "YoggSaronState.h"
#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
void UpdateYoggSaronPortals(YoggSaronEncounterState& state, Player* bot);

std::optional<Position> YoggSaronPortalWalkSpot(Player* bot);
bool YoggSaronPortalWalkPending(Player* bot);
bool YoggSaronPortalDash(Player* bot);
bool YoggSaronHealerOnTheWayDown(Player* bot);
bool YoggSaronOwnsPortalWalk(Player* bot);

bool PortalWalkDue(Player* bot);
bool WalkToPortal(YoggSaronWalker& legs, Player* bot);
bool PortalClickDue(Player* bot);
bool ClickPortal(Player* bot);
bool FellFromFloor(Player* bot);
bool BackOntoFloor(YoggSaronWalker& legs, Player* bot);
bool FollowsInPhase2(Player* bot);
bool StopFollowing(Player* bot);
}

#endif
