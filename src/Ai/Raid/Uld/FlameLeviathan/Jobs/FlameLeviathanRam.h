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
Unit* PursuedVehicle(Player* bot);
Unit* RamCentre(Player* bot);
bool IsChased(Player* member);
bool MustClearRam(Player* bot);
}

#endif
