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
enum class IronAssemblyBattleRezStep : uint8
{
    None,
    Walk,
    Cast,
};

struct IronAssemblyBattleRez
{
    Player* tank = nullptr;
    uint32 spellId = 0;
    IronAssemblyBattleRezStep step = IronAssemblyBattleRezStep::None;
    Position walkTo;
};

bool IronAssemblyBattleRezDuty(PlayerbotAI* botAI, Player* bot, IronAssemblyBattleRez& duty);
void ElectIronAssemblyRez(IronAssemblyEncounterState& state, PlayerbotAI* botAI, Player* bot,
                          IronAssemblyTargets const& targets);
}

#endif
