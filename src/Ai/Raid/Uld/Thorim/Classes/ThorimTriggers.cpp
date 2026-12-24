/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimTriggers.h"

#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidDefensive.h"
#include "ThorimArena.h"
#include "ThorimBalcony.h"
#include "ThorimColossus.h"
#include "ThorimFrostAura.h"
#include "ThorimGauntlet.h"
#include "ThorimHealing.h"
#include "ThorimHands.h"
#include "ThorimLateHolds.h"
#include "ThorimLightning.h"
#include "ThorimPets.h"
#include "ThorimStartPack.h"
#include "ThorimState.h"
#include "ThorimStands.h"
#include "ThorimTanks.h"
#include "ThorimTargets.h"

using namespace UldThorim;

bool ThorimDpsPriorityTrigger::IsActive() { return IsThorimDpsPriorityDue(botAI, bot); }

bool ThorimGauntletPositioningTrigger::IsActive() { return IsThorimGauntletFollowDue(botAI, bot); }

bool ThorimGauntletLeverTrigger::IsActive() { return IsThorimLeverDue(botAI, bot); }

bool ThorimGauntletLeadTrigger::IsActive() { return IsThorimGauntletLeadDue(botAI, bot); }

bool ThorimGiantSightTrigger::IsActive()
{
    Position step;
    return ThorimGiantSightStep(botAI, bot, step);
}

bool ThorimPackSeekTrigger::IsActive() { return IsThorimPackSeekDue(botAI, bot); }

bool ThorimRimDropTrigger::IsActive()
{
    Position spot;
    return ThorimRimDrop(botAI, bot, spot);
}

bool ThorimBalconyAdvanceTrigger::IsActive() { return IsThorimBalconyAdvanceDue(botAI, bot); }

bool ThorimArenaPositioningTrigger::IsActive() { return IsThorimArenaWalkDue(botAI, bot); }

bool ThorimFallFromFloorTrigger::IsActive()
{
    if (bot->GetDistance(ULDUAR_THORIM_NEAR_ARENA_CENTER) > ULDUAR_THORIM_FLOOR_RANGE)
        return false;

    return bot->GetPositionZ() < ULDUAR_THORIM_AXIS_Z_PATHING_ISSUE_DETECT;
}

bool ThorimPhase2PositioningTrigger::IsActive() { return IsThorimPhase2WalkDue(botAI, bot); }

bool ThorimUnreachableTrigger::IsActive()
{
    Unit* boss = ThorimUnreachableBy(botAI, bot);
    Position step;
    return boss && ThorimUnreachableStep(bot, boss, step);
}

bool ThorimRunicSmashTrigger::IsActive() { return IsThorimRunicSmashDodgeDue(botAI, bot); }

bool ThorimRunicBarrierBailTrigger::IsActive() { return IsThorimBarrierBailDue(botAI, bot); }

bool ThorimFrostAuraTrigger::IsActive()
{
    return IsThorimFrostAuraPaladin(bot) && !botAI->HasAura("frost resistance aura", bot);
}

bool ThorimPetLeashTrigger::IsActive()
{
    std::vector<Unit*> pets;
    return ThorimUnreachablePets(botAI, bot, pets) || ThorimStrayPets(botAI, bot, pets) ||
           ThorimPetsOffRingSlot(botAI, bot, pets);
}

bool ThorimChargedOrbTrigger::IsActive()
{
    Position spot;
    return ThorimChargedOrbEscape(botAI, bot, spot);
}

bool ThorimArenaLeashTrigger::IsActive() { return ThorimArenaLeashBreached(botAI, bot); }

bool ThorimResetEncounterStateTrigger::IsActive()
{
    return ThorimFollowMasterRestoreDue(bot);
}

bool ThorimUnbalancingStrikeSwapTrigger::IsActive() { return IsThorimStrikeSwapDue(botAI, bot); }

bool ThorimStrikeHealTrigger::IsActive()
{
    uint32 untilMs = 0;
    return ThorimStrikeHealTarget(botAI, bot, untilMs) != nullptr;
}

bool ThorimSlowDispelTrigger::IsActive()
{
    char const* spell = nullptr;
    return ThorimSlowDispelTarget(botAI, bot, spell) != nullptr;
}

bool ThorimInnervateTrigger::IsActive() { return ThorimInnervateTarget(botAI, bot) != nullptr; }

bool ThorimTankPickupTrigger::IsActive() { return IsThorimTankPickupDue(botAI, bot); }

bool ThorimWaitingTankSwingTrigger::IsActive()
{
    if (!ThorimTankWaitingOnHolder(botAI, bot) || !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING))
        return false;

    Unit* victim = bot->GetVictim();
    return victim && victim == GetThorim(botAI);
}

bool ThorimPersonalDefensiveTrigger::IsActive()
{
    RaidPredictedHit hit;
    return static_cast<bool>(GetRaidPersonalDefensive(
        botAI, ULDUAR_THORIM_DEFENSIVE_SCOPE, GetThorimLightningChargeHit(botAI, hit) ? &hit : nullptr));
}

bool ThorimLateHoldCooldownTrigger::IsActive() { return !ThorimLateHoldCooldowns(botAI, bot).empty(); }

bool ThorimLateHoldExternalTrigger::IsActive()
{
    char const* spell = nullptr;
    return ThorimLateHoldExternalTarget(botAI, bot, spell) != nullptr;
}

bool ThorimHandTrigger::IsActive()
{
    uint32 spellId = 0;
    return ThorimHandTarget(botAI, bot, spellId) != nullptr;
}

bool ThorimSifBlizzardTrigger::IsActive() { return IsThorimSifBlizzardDue(botAI, bot); }
