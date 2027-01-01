/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionState.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SartharionFight.h"
#include "SartharionStateWrite.h"
#include "Timer.h"

namespace OsSartharion
{
RaidInstanceState<SartharionEncounterState> sartharionEncounterStates;

namespace
{
constexpr uint32 STATE_FRESH_MS = 1000;

constexpr SartharionTactics TWO_OFF_TANKS = {
    SHADRON_TANK_SPOT, RAID_LINE_X, RAID_LINE_TOLERANCE, 20000.0f, 40.0f, 0.0f, 0.0f};
constexpr SartharionTactics ONE_OFF_TANK = {VESPERON_TANK_SPOT, 3244.0f, 3.5f, 10000.0f, 60.0f, 60.0f, 30.0f};
}

SartharionEncounterState const& SartharionStateOf(Player* bot)
{
    static SartharionEncounterState const none{};
    if (!OsFightInProgress(bot, OS_DATA_SARTHARION))
        return none;

    SartharionEncounterState const* state = sartharionEncounterStates.Find(bot->GetInstanceId());
    return state && getMSTimeDiff(state->refreshedMs, getMSTime()) <= STATE_FRESH_MS ? *state : none;
}

SartharionTactics const& SartharionTacticsOf(SartharionEncounterState const& state)
{
    return state.loneOffTank ? ONE_OFF_TANK : TWO_OFF_TANKS;
}

uint32 EncounterElapsedMs(Player* bot)
{
    uint32 const startMs = SartharionStateOf(bot).fightStartMs;
    return startMs ? getMSTimeDiff(startMs, getMSTime()) : 0;
}

void Mark(std::unordered_set<ObjectGuid>& marked, Player* player, bool wanted)
{
    if (wanted)
        marked.insert(player->GetGUID());
    else
        marked.erase(player->GetGUID());
}

void ResetSartharionEncounter(PlayerbotAI* botAI)
{
    sartharionEncounterStates.Reset(botAI->GetBot()->GetInstanceId());
}

void SartharionNoteDrag(Player* bot, uint32 startedMs, uint32 arrivedMs)
{
    SartharionEncounterState& state = sartharionEncounterStates.For(bot->GetInstanceId());
    state.mainTankDragStartedMs = startedMs;
    state.mainTankDragArrivedMs = arrivedMs;
}

void SartharionNoteDragDone(Player* bot)
{
    sartharionEncounterStates.For(bot->GetInstanceId()).mainTankDragged = true;
}

void SartharionNoteHealAhead(Player* healer, PredictiveHealing::HealAhead const& plan)
{
    PredictiveHealing::NoteAheadCast(sartharionEncounterStates.For(healer->GetInstanceId()).prediction, healer, plan);
}

void SartharionNoteSpikeHeal(Player* healer)
{
    PredictiveHealing::NoteSpikeCast(sartharionEncounterStates.For(healer->GetInstanceId()).prediction, healer);
}
}
