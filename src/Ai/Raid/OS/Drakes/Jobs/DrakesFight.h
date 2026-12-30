/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESFIGHT_H
#define _PLAYERBOT_DRAKESFIGHT_H

#include "DrakesState.h"
#include "RaidBurstWindow.h"
#include "RaidRows.h"

namespace OsDrakes
{
bool DrakeLive(Player* bot, SoloDrake const& drake);
bool OnFissure(Player* bot, SoloDrake const& drake);
std::optional<Stand> FissureEscape(Player* bot, SoloDrake const& drake);

bool TankOffDrake(Player* bot, SoloDrake const& drake);
bool TankDrake(RaidTankAction& act, Player* bot, SoloDrake const& drake);
uint32 DrakeTankButton(Player* bot, SoloDrake const& drake);
void CallHumanDrakeTanks(Player* sender, SoloDrake const& drake);
bool VetoDrakeTank(Player* bot, Action* action, SoloDrake const& drake);

GameObject* DrakeEntryPortal(Player* bot, SoloDrake const& drake);
GameObject* DrakeExitPortal(Player* bot, SoloDrake const& drake);

Unit* DrakeTarget(Player* bot, SoloDrake const& drake);
bool HasDrakeTarget(Player* bot, SoloDrake const& drake);
bool InDrakesFront(Player* bot, SoloDrake const& drake);
RaidBurstWindow ShadronBurstWindow(PlayerbotAI* botAI);
}

#endif
