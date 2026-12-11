/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYSTANDS_H
#define PLAYERBOTS_ULDIRONASSEMBLYSTANDS_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
bool TryGetIronAssemblyRaidSpot(PlayerbotAI* botAI, Player* bot, Position& position, float* tolerance = nullptr);

bool IronAssemblyTakesRuneOfPower(Player* bot);
bool IronAssemblyOnRuneOfPower(PlayerbotAI* botAI);

bool TryGetIronAssemblyMeleeRuneSpot(PlayerbotAI* botAI, Player* bot, Position& spot);

bool IsIronAssemblyMeleeRuneDue(PlayerbotAI* botAI, Player* bot);
bool IsIronAssemblyRaidPositionDue(PlayerbotAI* botAI, Player* bot);

bool IronAssemblyTakesRaidSpot(PlayerbotAI* botAI, Player* member);
void UpdateIronAssemblyStackShift(IronAssemblyEncounterState& state, PlayerbotAI* botAI);
void EnsureIronAssemblySpreadSlot(IronAssemblyEncounterState& state, PlayerbotAI* botAI, Player* bot);
}

#endif
