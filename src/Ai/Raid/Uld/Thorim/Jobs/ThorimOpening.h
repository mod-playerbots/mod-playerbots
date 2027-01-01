/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMOPENING_H
#define PLAYERBOTS_ULDTHORIMOPENING_H

#include "ThorimCommon.h"

namespace UldThorim
{
struct ThorimEncounterState;

std::optional<uint32> ThorimPhase2ElapsedMs(Player* bot);
Spot ThorimBalconyHoldSpot(Player* bot);
Spot ThorimOpeningSpot(Player* bot);
bool ThorimLustHeld(Player* bot);
void UpdateThorimOpening(ThorimEncounterState& state, Player* bot);
}

#endif
