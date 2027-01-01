/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYNATURE_H
#define PLAYERBOTS_ULDIRONASSEMBLYNATURE_H

#include "IronAssemblyCommon.h"
#include "RaidResistAura.h"

namespace UldIronAssembly
{
struct IronAssemblyEncounterState;

uint8 ResistWantedSchools(PlayerbotAI* botAI, uint8 previous);
inline constexpr RaidResistAuraConfig ULD_IRON_ASSEMBLY_RESIST_AURA{ULDUAR_MAP_ID, &ResistWantedSchools,
                                                                   nullptr};
bool NatureHunter(PlayerbotAI* botAI);

void ElectNatureTotem(IronAssemblyEncounterState& state, Player* bot);
Player* NatureTotemShaman(Player* bot);
bool HoldsNatureTotem(Player* bot);
bool NatureTotemDue(Player* bot);
bool RaiseNatureTotem(Player* bot);
}

#endif
