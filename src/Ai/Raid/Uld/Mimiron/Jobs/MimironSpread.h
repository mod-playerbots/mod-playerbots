/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONSPREAD_H
#define PLAYERBOTS_ULDMIMIRONSPREAD_H

#include "MimironActions.h"
#include "MimironState.h"

namespace UldMimiron
{
std::optional<MimironSlot> const& SlotOf(Player* bot);
void UpdateSpread(MimironFightState& state, Player* bot);

bool FormationHeld(Player* bot);
bool HasSlot(Player* bot);
bool ReachesForFlier(Player* bot);
bool SpreadWalkDue(Player* bot);
bool WalkToSlot(MimironMover& mover, Player* bot);

bool DisperseSet(Player* bot);
bool DisperseResetDue(Player* bot);
bool ResetDisperse(Player* bot);
bool DisperseDue(Player* bot);
bool SetDisperse(RaidWalkAction& walk, Player* bot);
}

#endif
