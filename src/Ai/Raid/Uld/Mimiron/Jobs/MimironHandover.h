/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONHANDOVER_H
#define PLAYERBOTS_ULDMIMIRONHANDOVER_H

#include "MimironState.h"

namespace UldMimiron
{
void UpdateSeedClock(MimironHandoverState& state, Player* bot);
void UpdateHandover(MimironHandoverState& state, Player* bot);
void ResetHandover(MimironHandoverState& state);

MimironHandoverStep HandoverStepOf(Player* bot);
std::optional<MimironSlot> HoldSlot(Player* bot);
std::optional<MimironSlot> PocketSlot(Player* bot);

bool OpeningPocketHeld(Player* bot);
bool OpeningPocketDue(Player* bot);
bool WalkToOpeningPocket(RaidWalkAction& walk, Player* bot);

bool HandoverDrinkHeld(Player* bot);
bool HandoverFollowHeld(Player* bot);
}

#endif
