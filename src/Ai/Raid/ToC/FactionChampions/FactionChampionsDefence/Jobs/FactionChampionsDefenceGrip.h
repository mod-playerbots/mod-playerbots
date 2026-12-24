/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCEGRIP_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCEGRIP_H

#include <vector>

#include "FactionChampionsDefenceCommon.h"
#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
bool DeriveGripStand(Unit* target, Position const& packCentre, Position& stand);
void UpdateGrip(FactionChampionsDefenceState& state, PlayerbotAI* botAI, std::vector<Member> const& members,
                std::vector<Unit*> const& champions, Unit* killTarget, uint32 now);
void UpdateGuard(FactionChampionsDefenceState& state, Player* bot, std::vector<Unit*> const& champions, uint32 now);

Unit* FactionChampionsGripTarget(PlayerbotAI* botAI, Position& stand);

bool FactionChampionsGripPending(PlayerbotAI* botAI);

bool FactionChampionsSpellHoldsTarget(uint32 spellId);

bool FactionChampionsGripGuarded(PlayerbotAI* botAI, Unit* champion);

bool FactionChampionsGripGuardActive(PlayerbotAI* botAI);

uint32 FactionChampionsPetAutocastToggle(PlayerbotAI* botAI, bool& enable);
}

#endif
