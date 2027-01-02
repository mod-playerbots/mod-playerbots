/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCETOTEMS_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCETOTEMS_H

#include <vector>

#include "FactionChampionsDefenceCommon.h"

class Player;
class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
void UpdateTotemKillers(FactionChampionsDefenceState& state, Player* bot, std::vector<Member> const& members);

Unit* FactionChampionsTotemTarget(PlayerbotAI* botAI);
}

#endif
