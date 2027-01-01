/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYREBUFF_H
#define PLAYERBOTS_ULDIRONASSEMBLYREBUFF_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
struct IronAssemblyEncounterState;

void UpdateTankRises(IronAssemblyEncounterState& state, Player* bot);
bool RebuffDue(Player* bot);
bool RebuffTank(Player* bot);
}

#endif
