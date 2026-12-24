/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYNATURE_H
#define PLAYERBOTS_ULDIRONASSEMBLYNATURE_H

#include "Define.h"
#include "RaidResistAura.h"
#include "UldData.h"

class Player;
class PlayerbotAI;

namespace UldIronAssembly
{
struct IronAssemblyEncounterState;

uint8 IronAssemblyResistWantedSchools(PlayerbotAI* botAI, uint8 previous);
inline constexpr RaidResistAuraConfig ULD_IRON_ASSEMBLY_RESIST_AURA{ULDUAR_MAP_ID, &IronAssemblyResistWantedSchools,
                                                                   nullptr};
bool IsIronAssemblyNatureHunter(PlayerbotAI* botAI);

Player* IronAssemblyNatureTotemShaman(PlayerbotAI* botAI);
bool IsIronAssemblyNatureTotemShaman(PlayerbotAI* botAI);
void ElectIronAssemblyNatureTotem(IronAssemblyEncounterState& state, Player* bot);

enum class IronAssemblyNatureTotemStep : uint8
{
    None,
    SetButton,
    Drop,
};

IronAssemblyNatureTotemStep IronAssemblyNatureTotemNext(PlayerbotAI* botAI);
uint32 IronAssemblyNatureTotemSpell(Player* bot);
}

#endif
