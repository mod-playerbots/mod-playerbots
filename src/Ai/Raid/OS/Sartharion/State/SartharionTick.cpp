/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionState.h"

#include "EncounterHelpers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SartharionCommon.h"
#include "SartharionDefensives.h"
#include "SartharionDrakes.h"
#include "SartharionHealing.h"
#include "SartharionRealm.h"
#include "SartharionStateWrite.h"
#include "SartharionTanks.h"
#include "SartharionTargets.h"
#include "SartharionTsunami.h"
#include "SartharionWindows.h"
#include "Timer.h"

namespace OsSartharion
{
void TickSartharion(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || !bot->IsAlive() || bot->GetMapId() != OS_MAP_ID)
        return;

    SartharionEncounterState& state = sartharionEncounterStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();
    if (!state.fightStartMs)
        state.fightStartMs = now;
    state.refreshedMs = now;
    if (HasTwilightShift(bot))
        state.shiftedMs[bot->GetGUID()] = now;

    if (OnThePlatform(bot))
        UpdateSartharionWindows(state, bot);

    if (!state.portalSquadElected)
    {
        state.loneOffTank = !RaidHasSecondOffTank(bot);
        ElectPortalSquad(state, bot);
    }
    state.drakesGone = EveryDrakeGone(bot);
    UpdateTenebronWait(state, bot);
    UpdateShadronTrip(state, bot);
    UpdateVesperonTrip(state, bot);
    UpdateSquadShort(state, bot);
    UpdateRealmRetreat(state, bot);

    UpdateSartharionThreatBrake(state, bot);
    UpdateOffTankChase(state, bot);
    UpdateTsunamiClock(state, bot);

    WarnWithoutOffTank(state, bot);
    InterruptForGuardianSpirit(bot);

    if (!EncounterHelpers::IsMechanicTrackerBot(bot, OS_MAP_ID))
        return;

    CallHumanTanks(bot);
}
}
