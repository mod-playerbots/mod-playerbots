/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_EOEENCOUNTER_DRAKES_H
#define PLAYERBOTS_EOEENCOUNTER_DRAKES_H

#include "EoEEncounter_Malygos.h"

namespace EyeOfEternity
{
bool FlyDrake(RaidWalkAction& act, Player* bot);
bool FightFromDrake(Player* bot);
bool IsSurgeTarget(Player* bot);
bool ShieldFromSurge(Player* bot);
}

#endif
