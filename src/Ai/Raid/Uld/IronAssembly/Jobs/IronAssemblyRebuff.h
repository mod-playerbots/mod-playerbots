/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYREBUFF_H
#define PLAYERBOTS_ULDIRONASSEMBLYREBUFF_H

#include "Define.h"

class Player;
class PlayerbotAI;

namespace UldIronAssembly
{
struct IronAssemblyEncounterState;

struct IronAssemblyTankRebuff
{
    Player* tank = nullptr;
    uint32 spellId = 0;
};

bool IronAssemblyTankRebuffDuty(PlayerbotAI* botAI, Player* bot, IronAssemblyTankRebuff& duty);
void UpdateIronAssemblyTankRises(IronAssemblyEncounterState& state, Player* bot);
}

#endif
