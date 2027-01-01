/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyState.h"
#include "IronAssemblyStateWrite.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include <algorithm>

namespace UldIronAssembly
{
namespace
{
constexpr uint32 STATE_STALE_MS = 1000;
}

RaidInstanceState<IronAssemblyEncounterState> ironAssemblyStates;

IronAssemblyEncounterState const* IronAssemblyStateOf(Player const* bot)
{
    IronAssemblyEncounterState const* state = ironAssemblyStates.Find(bot->GetInstanceId());
    bool const fresh = state && state->refreshMs && getMSTimeDiff(state->refreshMs, getMSTime()) <= STATE_STALE_MS;
    return fresh ? state : nullptr;
}

void NoteSpikeHeal(Player* healer)
{
    if (IronAssemblyEncounterState* state = ironAssemblyStates.Find(healer->GetInstanceId()))
        PredictiveHealing::NoteSpikeCast(state->prediction, healer);
}

bool HoldsSpreadSlot(Player* bot)
{
    IronAssemblyEncounterState const* state =
        bot->GetInstanceId() ? ironAssemblyStates.Find(bot->GetInstanceId()) : nullptr;
    return state && state->spreadSlots.count(bot->GetGUID());
}

bool SpreadSlotStale(Player* bot)
{
    auto const untouched = [](Unit* member) { return member && member->GetHealth() >= member->GetMaxHealth(); };
    return HoldsSpreadSlot(bot) && std::ranges::all_of(ViewOf(bot).members.All(), untouched);
}

bool DropSpreadSlot(Player* bot)
{
    if (IronAssemblyEncounterState* state = ironAssemblyStates.Find(bot->GetInstanceId()))
        state->spreadSlots.erase(bot->GetGUID());

    return false;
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
    state->lastRune = IronAssemblyLastRune();
    state->steelbreakerAloneAtMs = 0;
    state->stackShiftHeading = -1;
    PredictiveHealing::Stop(state->prediction);
}
}
