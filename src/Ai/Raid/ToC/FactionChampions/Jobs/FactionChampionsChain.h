/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSCHAIN_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSCHAIN_H

#include "FactionChampionsState.h"
#include "Position.h"

class Creature;
class Player;
class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
void CloseChain(GripChainState& chain);
void AdvanceChain(Player* bot, GripChainState& chain, uint32 now);
void StartChain(Player* bot, GripChainState& chain, Unit* target);
Creature* OpenChainOf(Player* bot, GripChainState const*& chain);

bool FactionChampionsChainLink(PlayerbotAI* botAI);

bool FactionChampionsChainGripDue(PlayerbotAI* botAI);

Unit* FactionChampionsChainGripTarget(PlayerbotAI* botAI, Position& stand, bool& walkOnly);

ObjectGuid FactionChampionsChainTarget(Player* bot);

bool FactionChampionsChainGuarded(Player* bot, Unit* champion);
}

#endif
