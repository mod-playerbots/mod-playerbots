/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyState.h"

#include "Group.h"
#include "IronAssemblyBattleRez.h"
#include "IronAssemblyMeltdown.h"
#include "IronAssemblyNature.h"
#include "IronAssemblyRebuff.h"
#include "IronAssemblyStands.h"
#include "IronAssemblyStateWrite.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "UldHardMode.h"
#include "Unit.h"

#include <algorithm>
#include <cstdio>

namespace UldIronAssembly
{
namespace
{
void UpdateIronAssemblyEngage(IronAssemblyEncounterState& state, IronAssemblyTargets const& targets)
{
    if (!IronAssemblyTargetsEngaged(targets))
        return;

    if (!state.engagedAtMs && targets.AliveCount() == 3)
        state.engagedAtMs = std::max<uint32>(getMSTime(), 1);
}
}

void TickIronAssembly(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID || !bot->GetInstanceId() || !IronAssemblyBotInHall(bot))
        return;

    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);

    IronAssemblyEncounterState& state = ironAssemblyStates.For(bot->GetInstanceId());
    state.refreshMs = std::max<uint32>(getMSTime(), 1);
    UpdateIronAssemblyEngage(state, targets);
    if (!IronAssemblyTargetsEngaged(targets))
        return;

    if (bot->getClass() == CLASS_SHAMAN)
        ElectIronAssemblyNatureTotem(state, bot);

    if (IronAssemblyTakesRaidSpot(botAI, bot))
    {
        UpdateIronAssemblyStackShift(state, botAI);
        if (IsSteelbreakerEmpowered(botAI, targets.steelbreaker, targets.molgeim, targets.brundir))
            EnsureIronAssemblySpreadSlot(state, botAI, bot);
    }

    if (PlayerbotAI::IsTank(bot))
        UpdateIronAssemblyMeltdownRunner(state, botAI, bot, targets);

    if (bot->getClass() == CLASS_DRUID && !PlayerbotAI::IsTank(bot))
        ElectIronAssemblyRez(state, botAI, bot, targets);

    UpdateIronAssemblyTankRises(state, bot);
}

void ResetIronAssemblyEncounter(PlayerbotAI* botAI)
{
    IronAssemblyEncounterState* state = ironAssemblyStates.Find(botAI->GetBot()->GetInstanceId());
    if (!state)
        return;

    state->engagedAtMs = 0;
    state->meltdownRunners.clear();
    state->rezDruid = ObjectGuid::Empty;
    state->rezTank = ObjectGuid::Empty;
    state->tankUpAtMs.clear();
}
}
