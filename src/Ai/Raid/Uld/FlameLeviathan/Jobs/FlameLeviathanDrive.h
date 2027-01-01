/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANDRIVE_H
#define PLAYERBOTS_ULDFLAMELEVIATHANDRIVE_H

#include "FlameLeviathanCommon.h"

namespace UldFlameLeviathan
{
bool DriveUrgent(Player* bot);
bool DriveVehicle(RaidWalkAction& act, Player* bot);
}

#endif
