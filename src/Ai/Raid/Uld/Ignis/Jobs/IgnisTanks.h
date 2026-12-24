/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISTANKS_H
#define PLAYERBOTS_ULDIGNISTANKS_H

#include "IgnisCommon.h"
#include "IgnisState.h"

class Player;

namespace UldIgnis
{
void UpdateIgnisTankArc(IgnisTankArcState& state, Unit* boss);

Position GetIgnisMainTankPosition(Player* bot);

Position GetIgnisMainTankLeg(Player* bot, Unit* boss, Position const& spot);

bool IsIgnisScorchWindow(Unit const* boss);

bool IsIgnisMainTankMoveDue(PlayerbotAI* botAI, Player* bot);
}

#endif
