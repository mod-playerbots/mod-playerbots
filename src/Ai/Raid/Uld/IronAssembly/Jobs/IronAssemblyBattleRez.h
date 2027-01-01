/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYBATTLEREZ_H
#define PLAYERBOTS_ULDIRONASSEMBLYBATTLEREZ_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
struct IronAssemblyEncounterState;

void UpdateRez(IronAssemblyEncounterState& state, Player* bot);
bool RezDue(Player* bot);
bool RaiseTank(RaidWalkAction& walker, Player* bot);
}

#endif
