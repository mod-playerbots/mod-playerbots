/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCEPROTECT_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCEPROTECT_H

#include <vector>

#include "FactionChampionsDefenceCommon.h"

class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
void UpdateProtect(FactionChampionsDefenceState& state, std::vector<Member> const& members,
                   std::vector<Unit*> const& champions);
void UpdateFreedom(FactionChampionsDefenceState& state, std::vector<Member> const& members,
                   std::vector<Unit*> const& champions);

Unit* FactionChampionsProtectTarget(PlayerbotAI* botAI, uint32& spellId);

Unit* FactionChampionsFreedomTarget(PlayerbotAI* botAI, uint32& spellId);
}

#endif
