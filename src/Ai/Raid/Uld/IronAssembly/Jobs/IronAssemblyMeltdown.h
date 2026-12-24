/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYMELTDOWN_H
#define PLAYERBOTS_ULDIRONASSEMBLYMELTDOWN_H

#include "IronAssemblyCommon.h"

namespace UldIronAssembly
{
enum class IronAssemblyMeltdownRole : uint8
{
    None,
    Hold,
    NoPartner,
    Taunt,
    Run,
    Parked,
    Late,
};

IronAssemblyMeltdownRole IronAssemblyMeltdownRoleFor(PlayerbotAI* botAI, Player* bot);
Position IronAssemblyMeltdownPoint();

bool IronAssemblyMeltdownMeleeWindow(PlayerbotAI* botAI);

bool TryGetIronAssemblyMeltdownStepOut(PlayerbotAI* botAI, Player* bot, Position& spot);

bool IronAssemblyUseNitroBoosts(Player* bot, float walk);

bool IronAssemblyMeltdownRunner(Player* member, Unit* steelbreaker);
void UpdateIronAssemblyMeltdownRunner(IronAssemblyEncounterState& state, PlayerbotAI* botAI, Player* bot,
                                      IronAssemblyTargets const& targets);
}

#endif
