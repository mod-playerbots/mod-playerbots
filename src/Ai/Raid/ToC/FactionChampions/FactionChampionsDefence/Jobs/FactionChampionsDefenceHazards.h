/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCEHAZARDS_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCEHAZARDS_H

#include <vector>

#include "EncounterHelpers.h"
#include "FactionChampionsDefenceCommon.h"
#include "Position.h"

class Player;
class PlayerbotAI;

namespace ToCFactionChampionsFight
{
void UpdateHazards(FactionChampionsDefenceState& state, Player* bot, std::vector<Member> const& members);
void BreakCastsInAoe(FactionChampionsDefenceState& state, std::vector<Member> const& members, uint32 now);

bool FactionChampionsInAoe(PlayerbotAI* botAI);
std::vector<EncounterHelpers::HazardCircle> FactionChampionsAoeClearances(PlayerbotAI* botAI);
bool FactionChampionsReachIntoAoe(PlayerbotAI* botAI);

Position FactionChampionsAoeDodgeSpot(PlayerbotAI* botAI);
}

#endif
