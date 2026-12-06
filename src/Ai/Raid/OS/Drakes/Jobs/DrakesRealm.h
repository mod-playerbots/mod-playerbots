/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESREALM_H
#define _PLAYERBOT_DRAKESREALM_H

#include "DrakesCommon.h"

namespace OsDrakes
{
struct DrakesEncounterState;

bool DrakeRealmWorthEntering(Player* bot, SoloDrake drake);
bool DrakeSquadMember(Player* bot, SoloDrake drake);
bool DiscipleAlive(Player* bot, SoloDrake drake);

void ElectDrakeSquad(DrakesEncounterState& state, Player* bot, SoloDrake drake);
}

#endif
