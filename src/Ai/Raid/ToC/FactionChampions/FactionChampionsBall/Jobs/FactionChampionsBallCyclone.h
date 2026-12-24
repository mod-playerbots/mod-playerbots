/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSBALLCYCLONE_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSBALLCYCLONE_H

#include <vector>

#include "FactionChampionsBallState.h"
#include "Position.h"

class Player;
class PlayerbotAI;

namespace ToCFactionChampionsFight
{
void UpdateCycloneStands(BallState& state, PlayerbotAI* botAI, std::vector<Player*> const& members);

bool FactionChampionsCycloneStand(PlayerbotAI* botAI, Position& spot);
}

#endif
