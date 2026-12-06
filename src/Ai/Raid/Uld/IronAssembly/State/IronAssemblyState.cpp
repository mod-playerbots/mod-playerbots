/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyState.h"

#include "IronAssemblyStateWrite.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"

namespace UldIronAssembly
{
namespace
{
constexpr uint32 IRON_ASSEMBLY_STATE_STALE_MS = 1000;
}

RaidInstanceState<IronAssemblyEncounterState> ironAssemblyStates;

IronAssemblyEncounterState const* IronAssemblyStateOf(Player const* bot)
{
    IronAssemblyEncounterState const* state = bot ? ironAssemblyStates.Find(bot->GetInstanceId()) : nullptr;
    if (!state || !state->refreshMs || getMSTimeDiff(state->refreshMs, getMSTime()) > IRON_ASSEMBLY_STATE_STALE_MS)
        return nullptr;

    return state;
}

bool IronAssemblyOpenerBurstWindowOpen(PlayerbotAI* botAI)
{
    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);
    if (targets.AliveCount() < 3)
        return false;

    IronAssemblyEncounterState const* state = IronAssemblyStateOf(botAI->GetBot());
    return state && state->engagedAtMs &&
           GetMSTimeDiffToNow(state->engagedAtMs) < ULDUAR_IRON_ASSEMBLY_OPENER_BURST_WINDOW_MS;
}

bool IronAssemblyEncounterStateIsStale(PlayerbotAI* botAI)
{
    IronAssemblyTargets targets;
    GatherIronAssemblyTargets(botAI, targets);

    return IronAssemblyCouncilAtFullHealth(targets);
}

bool IronAssemblyBotHasEncounterState(Player* bot)
{
    if (!bot || !bot->GetInstanceId())
        return false;

    IronAssemblyEncounterState const* state = ironAssemblyStates.Find(bot->GetInstanceId());
    return state && state->spreadSlots.count(bot->GetGUID()) > 0;
}

void ResetIronAssemblyEncounterState(Player* bot, bool clearInstance)
{
    if (!bot)
        return;

    if (clearInstance)
    {
        ironAssemblyStates.Reset(bot->GetInstanceId());
        return;
    }

    IronAssemblyEncounterState* state = ironAssemblyStates.Find(bot->GetInstanceId());
    if (!state)
        return;

    state->spreadSlots.erase(bot->GetGUID());
}
}
