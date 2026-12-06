/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANBOARDING_H
#define PLAYERBOTS_ULDFLAMELEVIATHANBOARDING_H

#include "FlameLeviathanState.h"

namespace UldFlameLeviathan
{
void DealFlameLeviathanSeats(FlameLeviathanState& state, PlayerbotAI* botAI, Player* bot);
Unit* FlameLeviathanVehicleToBoard(PlayerbotAI* botAI);
}

#endif
