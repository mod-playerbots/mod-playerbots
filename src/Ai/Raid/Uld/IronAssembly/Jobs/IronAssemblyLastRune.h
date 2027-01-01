/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYLASTRUNE_H
#define PLAYERBOTS_ULDIRONASSEMBLYLASTRUNE_H

#include "IronAssemblyState.h"

namespace UldIronAssembly
{
struct HeldTankSpot
{
    Position at;
    float tolerance = ULDUAR_IRON_ASSEMBLY_LAST_RUNE_TANK_TOLERANCE;
    bool backpedal = false;
};

IronAssemblyLastRune const* HeldRune(Player const* bot);
std::optional<HeldTankSpot> HeldTankSpotOf(Player* bot, Unit* boss);
bool HealerWaits(Player* bot);
void UpdateLastRune(IronAssemblyEncounterState& state, Player* bot);
}

#endif
