/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimState.h"

#include "Player.h"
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
#include "ThorimRing.h"
#include "ThorimSquads.h"
#include "ThorimStartPack.h"
#include "ThorimStateWrite.h"
#include "ThorimTanks.h"
#include "Timer.h"
#include "Unit.h"

namespace UldThorim
{
namespace
{
void UpdateThorimEngagement(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    if (Unit* boss = GetThorim(botAI))
        TrackThorimEngagement(state, boss);
}

void ScanThorimHazards(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    if (ThorimPhase2Active(botAI))
    {
        ScanThorimOrb(state, bot, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
        if (bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        {
            ScanThorimBlizzard(state, bot);
            ScanThorimSifLanding(state, bot);
        }

        return;
    }

    Unit* boss = GetThorim(botAI);
    if (boss && boss->IsAlive() && boss->GetPositionZ() >= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD &&
        GetThorimSquad(botAI, bot) == ThorimSquad::Arena)
        ScanThorimOrb(state, bot, SPELL_THORIM_CHARGE_ORB);
}
}

void TickThorim(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID || !NearThorimEncounter(bot))
        return;

    ThorimEncounterState& state = thorimStates.For(bot->GetInstanceId());
    state.refreshMs = getMSTime();

    UpdateThorimEngagement(state, botAI);
    RefreshThorimBoss(state, botAI);
    if (GetThorim(botAI))
        UpdateThorimSquads(state, bot);

    RefreshThorimColossus(state, botAI);
    TickRunicSmash(state, botAI, bot);
    UpdateThorimGauntletLead(state, botAI, bot);
    ThorimTickStartPack(state, botAI, bot);
    RefreshThorimBalconyLookups(state, botAI, bot);
    ScanThorimHazards(state, botAI, bot);
    UpdateThorimOpening(state, botAI, bot);
    UpdateThorimCamp(state, botAI, bot);
    UpdateThorimRing(state, botAI, bot);
    TrackThorimUnreachable(state, botAI);

    ThorimTickBarrierBail(state, botAI, bot);
    ThorimTickLateHolds(state, botAI);
    ThorimTickHands(state, botAI);
    ThorimTickHumanTankCalls(state, botAI);
    ThorimTickAnchorTank(state, botAI);
    ThorimTickUnbalancingStrike(state, botAI);
    ThorimTickFrostAuraPaladin(state, botAI);
    ThorimTickChainLightning(state, botAI);
    ThorimTickCampCastBreaks(state, botAI);
    ThorimTickFrostNovaCastBreaks(state, botAI);
    ThorimTickRunicSmashCastBreaks(state, botAI);
}
}
