/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCESNARES_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCESNARES_H

#include <vector>

#include "FactionChampionsDefenceCommon.h"
#include "Position.h"

class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
void UpdateSnares(FactionChampionsDefenceState& state, PlayerbotAI* botAI, std::vector<Member> const& members,
                  std::vector<Unit*> const& champions);

Unit* FactionChampionsSnareTarget(PlayerbotAI* botAI, uint32& spellId);

Unit* FactionChampionsIceChains(PlayerbotAI* botAI, uint32& spellId);

bool FactionChampionsIceReach(PlayerbotAI* botAI, Position& stand);
}

#endif
