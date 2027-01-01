/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "PlayerbotAI.h"
#include "ThorimBalcony.h"
#include "ThorimBlizzard.h"
#include "ThorimCamp.h"
#include "ThorimColossus.h"
#include "ThorimFrostAura.h"
#include "ThorimFrostNova.h"
#include "ThorimGauntlet.h"
#include "ThorimHands.h"
#include "ThorimHealing.h"
#include "ThorimLateHolds.h"
#include "ThorimLightning.h"
#include "ThorimOpening.h"
#include "ThorimPredict.h"
#include "ThorimRing.h"
#include "ThorimSquads.h"
#include "ThorimStartPack.h"
#include "ThorimState.h"
#include "ThorimTanks.h"
#include "Timer.h"

namespace UldThorim
{
namespace
{
void TrackEngagement(ThorimEncounterState& state, Unit* boss)
{
    if (boss->IsInCombat())
        state.resetDone.clear();

    if ((boss->GetHealth() < boss->GetMaxHealth() || boss->IsInCombat()) && ThorimAloft(boss))
        state.phase2StartMs = 0;
}

void ScanHazards(ThorimEncounterState& state, Player* bot)
{
    Unit* boss = GetThorim(bot);
    if (!ThorimPhase2Active(bot))
    {
        if (boss && boss->IsAlive() && ThorimAloft(boss) && GetThorimSquad(bot) == ThorimSquad::Arena)
            ScanThorimChargedOrb(state, bot);

        return;
    }

    ScanThorimLitOrb(state, bot);
    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return;

    ScanThorimBlizzard(state, bot);
    ScanThorimSifLanding(state, bot);
}
}

void TickThorim(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != ULDUAR_MAP_ID || !NearThorimEncounter(bot))
        return;

    ThorimEncounterState& state = WriteThorimState(bot);
    state.refreshMs = getMSTime();

    if (Unit* boss = GetThorim(bot))
        TrackEngagement(state, boss);

    RefreshThorimBoss(state, bot);
    if (GetThorim(bot))
        UpdateThorimSquads(state, bot);

    RefreshThorimColossus(state, bot);
    TickRunicSmash(state, bot);
    UpdateThorimGauntletLead(state, bot);
    ThorimTickStartPack(state, bot);
    RefreshThorimBalconyLookups(state, bot);
    ScanHazards(state, bot);
    UpdateThorimOpening(state, bot);
    UpdateThorimCamp(state, bot);
    UpdateThorimRing(state, bot);
    TrackThorimUnreachable(state, bot);

    ThorimTickBarrierBail(state, bot);
    ThorimTickLateHolds(state, bot);
    ThorimTickHands(state, bot);
    ThorimTickHumanTankCalls(state, bot);
    ThorimTickAnchorTank(state, bot);
    ThorimTickUnbalancingStrike(state, bot);
    ThorimTickFrostAuraPaladin(state, bot);
    ThorimTickChainLightning(state, bot);
    ThorimTickPrediction(state, bot);
    ThorimTickCampCastBreaks(state, bot);
    ThorimTickFrostNovaCastBreaks(state, bot);
    ThorimTickRunicSmashCastBreaks(state, bot);
}
}
