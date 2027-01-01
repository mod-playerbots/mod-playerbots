/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYPUNCH_H
#define PLAYERBOTS_ULDIRONASSEMBLYPUNCH_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
struct IronAssemblyEncounterState;

uint32 PunchDefensive(Player* bot);
void TickPrediction(IronAssemblyEncounterState& state, Player* bot);
Player* SpikeTank(Player* bot);
bool HealSpike(Player* bot);
}

#endif
