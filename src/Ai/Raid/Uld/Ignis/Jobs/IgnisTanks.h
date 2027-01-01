/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISTANKS_H
#define PLAYERBOTS_ULDIGNISTANKS_H

#include "IgnisCommon.h"
#include "IgnisState.h"

namespace UldIgnis
{
void StepArc(IgnisArc& arc, Unit* boss);
bool MainTankOffSpot(Player* bot);
bool DragToSpot(RaidWalkAction& act, Player* bot);
}

#endif
