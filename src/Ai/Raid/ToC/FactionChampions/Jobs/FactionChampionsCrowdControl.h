/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSCROWDCONTROL_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSCROWDCONTROL_H

#include <vector>

#include "FactionChampionsState.h"

class Player;
class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
uint32 PlayerCcAura(Unit* unit, int32* leftMs = nullptr);
void UpdateCcDuties(FactionChampionsState& state, Player* bot, std::vector<Player*> const& members, uint32 now);

Unit* FactionChampionsCcTarget(PlayerbotAI* botAI, uint32& spellId);

bool FactionChampionsHasCcDuty(PlayerbotAI* botAI, ObjectGuid member);

bool FactionChampionsCcProtected(PlayerbotAI* botAI, Unit* unit);

bool FactionChampionsHeldByBreakableCc(Unit* unit);

bool FactionChampionsBreaksOnDamage(uint32 spellId);

bool FactionChampionsCarriesGroupDot(Unit* unit);

bool FactionChampionsCycloneBot(Player* player);

bool FactionChampionsRangedDruid(Player* player);

bool FactionChampionsCatCaster(Player* player, bool rangedDruid, uint32 spellId);
}

#endif
