/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesState.h"

#include "DrakesStateWrite.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"

namespace OsDrakes
{
RaidInstanceState<DrakesEncounterState> drakesEncounterStates;

namespace
{
constexpr uint32 STATE_FRESH_MS = 1000;
}

DrakesEncounterState const* DrakesStateOf(Player* bot, SoloDrake drake)
{
    if (!SoloDrakeFightLive(bot, drake))
        return nullptr;

    DrakesEncounterState const* state = drakesEncounterStates.Find(bot->GetInstanceId());
    if (!state || getMSTimeDiff(state->refreshedMs, getMSTime()) > STATE_FRESH_MS)
        return nullptr;

    return state;
}

void ResetDrakesEncounter(PlayerbotAI* botAI) { drakesEncounterStates.Reset(botAI->GetBot()->GetInstanceId()); }
}
