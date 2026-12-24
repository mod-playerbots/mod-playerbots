/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionState.h"

#include "InstanceScript.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SartharionCommon.h"
#include "SartharionStateWrite.h"
#include "Timer.h"

namespace OsSartharion
{
RaidInstanceState<SartharionEncounterState> sartharionEncounterStates;

namespace
{
constexpr uint32 STATE_FRESH_MS = 1000;

bool SartharionFightLive(Player* bot)
{
    InstanceScript* instance = bot && bot->GetMapId() == OS_MAP_ID ? bot->GetInstanceScript() : nullptr;
    return instance && instance->GetBossState(OS_BOSS_SARTHARION) == IN_PROGRESS;
}
}

SartharionEncounterState const* SartharionStateOf(Player* bot)
{
    if (!SartharionFightLive(bot))
        return nullptr;

    SartharionEncounterState const* state = sartharionEncounterStates.Find(bot->GetInstanceId());
    if (!state || getMSTimeDiff(state->refreshedMs, getMSTime()) > STATE_FRESH_MS)
        return nullptr;

    return state;
}

bool LoneOffTankRaid(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->loneOffTank;
}

bool LeftRealmRecently(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    if (!state || HasTwilightShift(bot))
        return false;

    auto const shifted = state->shiftedMs.find(bot->GetGUID());
    return shifted != state->shiftedMs.end() && getMSTimeDiff(shifted->second, getMSTime()) <= REALM_REENGAGE_MS;
}

bool DrakesGone(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->drakesGone;
}

bool SquadWaitsForTenebron(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->tenebronWait;
}

bool ShadronTripDone(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->shadronTripDone;
}

bool SquadShort(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->squadShort;
}

bool SquadFinishesShadron(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->finishShadron;
}

void SartharionNoteDragStarted(Player* bot, uint32 startedMs)
{
    if (bot)
        sartharionEncounterStates.For(bot->GetInstanceId()).mainTankDragStartedMs = startedMs;
}

void SartharionNoteDragArrived(Player* bot, uint32 arrivedMs)
{
    if (bot)
        sartharionEncounterStates.For(bot->GetInstanceId()).mainTankDragArrivedMs = arrivedMs;
}

void SartharionNoteDragDone(Player* bot)
{
    if (bot)
        sartharionEncounterStates.For(bot->GetInstanceId()).mainTankDragged = true;
}

void ResetSartharionEncounter(PlayerbotAI* botAI)
{
    sartharionEncounterStates.Reset(botAI->GetBot()->GetInstanceId());
}
}
