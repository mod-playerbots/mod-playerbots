/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesFight.h"
#include "DrakesState.h"
#include "EncounterHelpers.h"
#include "Log.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidInstanceState.h"
#include "Timer.h"

namespace OsDrakes
{
namespace
{
constexpr uint32 STATE_FRESH_MS = 1000;

RaidInstanceState<DrakesEncounterState> drakesEncounterStates;
}

bool InDrakeSquad(Player* bot, SoloDrake const& drake)
{
    DrakesEncounterState const* state = drake.squad && OsFightInProgress(bot, drake.dataId)
                                            ? drakesEncounterStates.Find(bot->GetInstanceId())
                                            : nullptr;
    return state && getMSTimeDiff(state->refreshedMs, getMSTime()) <= STATE_FRESH_MS &&
           (state->*drake.squad).members.count(bot->GetGUID()) != 0;
}

void TickSoloDrake(PlayerbotAI* botAI, SoloDrake const& drake)
{
    Player* bot = botAI->GetBot();
    if (!bot || !bot->IsAlive() || !OsFightInProgress(bot, drake.dataId))
        return;

    DrakesEncounterState& state = drakesEncounterStates.For(bot->GetInstanceId());
    state.refreshedMs = getMSTime();

    if (drake.squad && !(state.*drake.squad).elected && bot->GetGroup())
    {
        for (ObjectGuid const& member : OsPortalSquadOf(bot))
            (state.*drake.squad).members.insert(member);

        (state.*drake.squad).elected = true;
    }

    if (!state.offTankWarned && !EncounterHelpers::GetGroupAssistTank(bot, 0))
    {
        state.offTankWarned = true;
        LOG_WARN("playerbots", "Obsidian Sanctum: raid has no assist tank for a solo drake, its whelps go untanked");
    }

    if (EncounterHelpers::IsMechanicTrackerBot(bot, OS_MAP_ID))
        CallHumanDrakeTanks(bot, drake);
}

void ResetDrakesEncounter(PlayerbotAI* botAI) { drakesEncounterStates.Reset(botAI->GetBot()->GetInstanceId()); }
}
