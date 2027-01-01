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
struct IronAssemblyEncounterState;

MeltdownRole MeltdownRoleOf(Player* bot);
bool MeltdownRunner(Player* member, Unit* steelbreaker);
void UpdateMeltdownRunner(IronAssemblyEncounterState& state, Player* bot);

bool RunsOut(Player* bot);
bool RunOut(RaidWalkAction& walker, Player* bot);
bool MeltdownMeleeWindow(Player* bot);
std::optional<Position> MeltdownStepOut(Player* bot);
bool StepOut(RaidWalkAction& walker, Player* bot);

void BoostWalk(Player* bot, float walk);
}

#endif
