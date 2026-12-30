/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SartharionDefensives.h"
#include "SartharionHealing.h"
#include "SartharionRealm.h"
#include "SartharionState.h"
#include "SartharionStateWrite.h"
#include "SartharionTanks.h"
#include "SartharionTargets.h"
#include "SartharionWaves.h"
#include "Timer.h"

namespace OsSartharion
{
void TickSartharion(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || !bot->IsAlive() || bot->GetMapId() != OS_MAP_ID)
        return;

    ForgetView(bot);
    SartharionEncounterState& state = sartharionEncounterStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();
    if (!state.fightStartMs)
        state.fightStartMs = now;
    state.refreshedMs = now;
    if (HasTwilightShift(bot))
        state.shiftedMs[bot->GetGUID()] = now;

    UpdateSartharionWindows(state, bot);

    if (!state.portalSquadElected)
    {
        state.loneOffTank = !RaidHasSecondOffTank(bot);
        ElectPortalSquad(state, bot);
    }
    state.drakesGone = DrakeGone(bot, OS_DATA_TENEBRON) && DrakeGone(bot, OS_DATA_SHADRON) &&
                       DrakeGone(bot, OS_DATA_VESPERON);
    UpdateTenebronWait(state, bot);
    UpdateShadronTrip(state, bot);
    UpdateVesperonTrip(state, bot);
    UpdateRealmRetreat(state, bot);

    UpdateBossThreatBrake(state, bot);
    UpdateDrakeThreatBrake(state, bot);
    UpdateOffTankChase(state, bot);
    UpdateOffTankHaul(state, bot);
    UpdateWaveClock(state, bot);

    WarnWithoutOffTank(state, bot);
    InterruptForGuardianSpirit(bot);
    if (OnThePlatform(bot))
        UpdatePrediction(state, bot);

    if (!EncounterHelpers::IsMechanicTrackerBot(bot, OS_MAP_ID))
        return;

    CallHumanTanks(bot);
    UpdateLooseBlazes(state, bot);
}
}
