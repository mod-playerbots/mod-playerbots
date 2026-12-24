/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesState.h"

#include "DrakesDefensives.h"
#include "DrakesRealm.h"
#include "DrakesStateWrite.h"
#include "EncounterHelpers.h"
#include "Log.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"

namespace OsDrakes
{
namespace
{
void TickDrake(PlayerbotAI* botAI, SoloDrake drake)
{
    Player* bot = botAI->GetBot();
    if (!bot || !bot->IsAlive() || !SoloDrakeFightLive(bot, drake))
        return;

    DrakesEncounterState& state = drakesEncounterStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();
    if (!state.fightStartMs)
        state.fightStartMs = now;
    state.refreshedMs = now;

    bool const elected = drake == SoloDrake::Shadron    ? state.shadronSquadElected
                         : drake == SoloDrake::Vesperon ? state.vesperonSquadElected
                                                        : true;
    if (!elected)
        ElectDrakeSquad(state, bot, drake);

    if (!state.offTankWarned && !EncounterHelpers::GetGroupAssistTank(bot, 0))
    {
        state.offTankWarned = true;
        LOG_WARN("playerbots", "Obsidian Sanctum: raid has no assist tank for a solo drake, its whelps go untanked");
    }

    if (EncounterHelpers::IsMechanicTrackerBot(bot, OS_MAP_ID))
        CallHumanDrakeTanks(bot, drake);
}
}

void TickTenebron(PlayerbotAI* botAI) { TickDrake(botAI, SoloDrake::Tenebron); }

void TickShadron(PlayerbotAI* botAI) { TickDrake(botAI, SoloDrake::Shadron); }

void TickVesperon(PlayerbotAI* botAI) { TickDrake(botAI, SoloDrake::Vesperon); }
}
