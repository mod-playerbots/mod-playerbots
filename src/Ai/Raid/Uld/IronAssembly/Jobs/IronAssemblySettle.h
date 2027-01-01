/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYSETTLE_H
#define PLAYERBOTS_ULDIRONASSEMBLYSETTLE_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
bool OpensOnStack(Player* bot, Position const& stack);
IronAssemblyStand const& SettleCaster(Player* bot);
IronAssemblyStand const& SettleMolgeimTank(Player* bot, Unit* molgeim);
}

#endif
