/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANRAM_H
#define PLAYERBOTS_ULDFLAMELEVIATHANRAM_H

#include "FlameLeviathanCommon.h"

namespace UldFlameLeviathan
{
Unit* FlameLeviathanPursuedVehicle(PlayerbotAI* botAI, Player* bot);
Unit* FlameLeviathanRamCentre(PlayerbotAI* botAI, Player* bot);
bool FlameLeviathanIsRamTarget(Player* bot);
bool FlameLeviathanInBatteringRamBlast(Unit* vehicleBase, Unit* centre);
bool FlameLeviathanShouldClearBatteringRam(PlayerbotAI* botAI, Player* bot);
bool FlameLeviathanDriveUrgent(PlayerbotAI* botAI, Player* bot);
}

#endif
