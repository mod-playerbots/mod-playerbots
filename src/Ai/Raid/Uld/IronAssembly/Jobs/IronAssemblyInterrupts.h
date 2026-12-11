/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYINTERRUPTS_H
#define PLAYERBOTS_ULDIRONASSEMBLYINTERRUPTS_H

class Player;
class PlayerbotAI;
class Unit;

namespace UldIronAssembly
{
char const* IronAssemblyReadyInterrupt(Player* bot, Unit* target);

char const* IronAssemblyInterruptDuty(PlayerbotAI* botAI, Player* bot, Unit* brundir);

bool IronAssemblyLightningWhirlActive(Unit* brundir);
bool IronAssemblyChainLightningCasting(Unit* brundir);
}

#endif
