/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYFOCUS_H
#define PLAYERBOTS_ULDIRONASSEMBLYFOCUS_H

class Player;
class PlayerbotAI;
class Unit;

namespace UldIronAssembly
{
Unit* IronAssemblyFocusTarget(PlayerbotAI* botAI);

Player* GetIronAssemblyRedirectTank(PlayerbotAI* botAI, Player* bot);
bool IsIronAssemblyRedirectDue(PlayerbotAI* botAI, Player* bot);
bool IsIronAssemblyDpsPriorityDue(PlayerbotAI* botAI, Player* bot);
}

#endif
