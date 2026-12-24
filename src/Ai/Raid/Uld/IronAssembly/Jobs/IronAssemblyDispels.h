/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYDISPELS_H
#define PLAYERBOTS_ULDIRONASSEMBLYDISPELS_H

class Player;
class PlayerbotAI;
class Unit;

namespace UldIronAssembly
{
bool IronAssemblyShieldOfRunesUp(Unit* molgeim);
bool IronAssemblyHasFusionPunch(Unit* unit);

bool IsIronAssemblyShieldOfRunesDispelDue(PlayerbotAI* botAI);
bool IsIronAssemblyFusionPunchDispelDue(PlayerbotAI* botAI, Player* bot);
}

#endif
