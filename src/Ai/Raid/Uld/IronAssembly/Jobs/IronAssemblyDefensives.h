/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYDEFENSIVES_H
#define PLAYERBOTS_ULDIRONASSEMBLYDEFENSIVES_H

#include "Define.h"

class Player;
class PlayerbotAI;

namespace UldIronAssembly
{
uint32 IronAssemblyFusionPunchIncomingMs(PlayerbotAI* botAI, Player* bot);

bool IsIronAssemblyFusionPunchDefensiveDue(PlayerbotAI* botAI, Player* bot);
}

#endif
