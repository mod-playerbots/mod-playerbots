/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSICE_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSICE_H

#include <vector>

#include "FactionChampionsState.h"

class Player;
class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
void UpdateIce(FactionChampionsState& state, std::vector<Player*> const& members);

Unit* FactionChampionsIceTarget(PlayerbotAI* botAI);

bool FactionChampionsHasIceDuty(PlayerbotAI* botAI);

ObjectGuid FactionChampionsIceDutyOf(Player* member);
}

#endif
