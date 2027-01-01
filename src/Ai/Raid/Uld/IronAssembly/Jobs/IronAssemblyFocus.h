/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYFOCUS_H
#define PLAYERBOTS_ULDIRONASSEMBLYFOCUS_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
Unit* FocusOf(Player* bot);
bool AttacksFocus(Player* bot);
bool AttackFocus(RaidTankAction& action, Player* bot);
Player* RedirectTank(Player* bot);
bool RedirectThreat(Player* bot);
}

#endif
