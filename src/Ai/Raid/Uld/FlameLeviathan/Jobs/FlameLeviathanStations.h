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
bool FlameLeviathanIsTarLead(PlayerbotAI* botAI, Player* bot);
Position FlameLeviathanRearPoint(Unit* boss, float standDist, float bearingOffset = 0.0f, float lead = 0.0f);
float FlameLeviathanStationLead(Unit* boss);
float FlameLeviathanStationBearingOffset(Player* bot, Unit* vehicleBase, float radius, float* fanHalf = nullptr);
float FlameLeviathanCentreTurn(Unit* boss, float fanHalf);
Position FlameLeviathanLeadPoint(Unit* boss, float standDist);
float FlameLeviathanTarLeadDistance(Unit* boss, Unit* pursued, float size);
}

#endif
