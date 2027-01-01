/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXANIMUS_H
#define PLAYERBOTS_ULDVEZAXANIMUS_H

#include "VezaxCommon.h"

namespace UldVezax
{
struct VezaxState;

void UpdateAnimusLead(VezaxState& state, Player* bot);

bool AnimusDue(Player* bot);
bool AnimusPhase(Player* bot);
bool AnimusIsOn(Player* bot);
bool AnimusOffAnchor(Player* bot);

Unit* AnimusToSwitchTo(Player* bot);
bool AttackAnimus(RaidTankAction& act, Player* bot);
Player* AnimusRedirectTank(Player* bot);
bool RedirectAnimus(Player* bot);
Player* TankToBringAnimusTo(Player* bot);
bool BringAnimusBack(RaidWalkAction& walker, Player* bot);
bool AnimusMeleeSpotDue(Player* bot);
bool WalkToAnimusMeleeSpot(RaidWalkAction& walker, Player* bot);
}

#endif
