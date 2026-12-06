/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYTANKS_H
#define PLAYERBOTS_ULDIRONASSEMBLYTANKS_H

#include <vector>

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
void GatherIronAssemblyTanks(PlayerbotAI* botAI, Player* bot, std::vector<Player*>& tanks);

Unit* IronAssemblyAssignedBoss(PlayerbotAI* botAI, Player* bot);

bool TryGetIronAssemblyTankSpot(PlayerbotAI* botAI, Player* bot, Position& position);

bool TryGetIronAssemblyBossTankSpot(PlayerbotAI* botAI, Unit* boss, Position& position);

bool TryGetIronAssemblyBossRuneOfPower(PlayerbotAI* botAI, Unit* boss, Position& rune);

bool IronAssemblyDesignedTankSpot(Unit* boss, Position& spot, float& bearing);

bool IronAssemblyHeldByOtherTank(Player* bot, Unit* boss);

Unit* IronAssemblyUnheldMemberToTaunt(PlayerbotAI* botAI, Player* bot);

bool IsIronAssemblyTankAssignmentDue(PlayerbotAI* botAI, Player* bot);
}

#endif
