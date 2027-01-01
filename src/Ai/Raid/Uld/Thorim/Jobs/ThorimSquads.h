/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMSQUADS_H
#define PLAYERBOTS_ULDTHORIMSQUADS_H

#include "ThorimCommon.h"

namespace UldThorim
{
struct ThorimEncounterState;
void UpdateThorimSquads(ThorimEncounterState& state, Player* bot);
ThorimSquad GetThorimSquad(Player* bot);
bool ThorimGauntletSquadOnClock(Player* bot);
bool ThorimCorridorFleeHeld(Player* bot);
}

#endif
