/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANSTATIONS_H
#define PLAYERBOTS_ULDFLAMELEVIATHANSTATIONS_H

#include "FlameLeviathanCommon.h"

namespace UldFlameLeviathan
{
bool IsTarLead(Player* bot);
float TarLeadDistance(Player* bot, Unit* boss);
Position AheadOf(Unit* boss, float standDist, float bearingOffset = 0.0f);
Position StationPoint(Player* bot, Unit* boss, float standDist, bool followsBoss);
}

#endif
