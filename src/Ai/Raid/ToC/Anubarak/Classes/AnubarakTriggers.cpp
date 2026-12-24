/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakTriggers.h"

#include "AnubarakBurrowers.h"
#include "AnubarakDodge.h"
#include "AnubarakHands.h"
#include "AnubarakHealing.h"
#include "AnubarakKite.h"
#include "AnubarakPhases.h"
#include "AnubarakSideTanks.h"
#include "AnubarakSpheres.h"
#include "AnubarakStands.h"
#include "AnubarakTanks.h"
#include "AnubarakTargets.h"
#include "AnubarakThreat.h"
#include "Playerbots.h"
#include "ToCData.h"
#include "ToCSharedHelpers.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCAnubarak;

bool AnubarakKiterNeedsImmunityTrigger::IsActive()
{
    return AnubarakEngaged(botAI) && AnubarakKiterNeedsImmunity(bot);
}

bool AnubarakRaidGathersTrigger::IsActive()
{
    return AnubarakEngaged(botAI) && AnubarakGathers(botAI) && !IsAnubarakDodgeHeld(botAI);
}

bool AnubarakHealerStandTrigger::IsActive() { return AnubarakHealerStandDue(botAI, bot); }

bool AnubarakRangedStandTrigger::IsActive() { return AnubarakRangedStandDue(botAI, bot); }

bool AnubarakDemonicCircleDueTrigger::IsActive() { return AnubarakDemonicCircleDue(botAI); }

bool AnubarakOnPermafrostTrigger::IsActive()
{
    return AnubarakEngaged(botAI) && !IsAnubarakDodgeHeld(botAI) && AnubarakNonTankOnPermafrost(bot);
}

bool AnubarakMeleeBurrowerStandTrigger::IsActive()
{
    return AnubarakMeleeNeedsBurrowerStand(botAI) && !IsAnubarakDodgeHeld(botAI);
}

bool AnubarakBurrowerLeadTrigger::IsActive()
{
    AnubarakBurrowerLead lead;
    return GetAnubarakBurrowerLead(botAI, lead) && lead.walk && !IsAnubarakDodgeHeld(botAI);
}

bool AnubarakKiteCatDropTrigger::IsActive() { return AnubarakKiteCatDropDue(botAI); }

bool AnubarakMainTankBearFormTrigger::IsActive() { return AnubarakMainTankBearDue(botAI); }

bool AnubarakTankNeedsRescueTrigger::IsActive()
{
    AnubarakTankRescue rescue;
    return GetAnubarakTankRescue(botAI, rescue);
}

bool AnubarakLustDueTrigger::IsActive() { return GetAnubarakLust(botAI) != nullptr; }

bool AnubarakChamberTriggerDueTrigger::IsActive() { return AnubarakChamberTriggerDue(botAI); }

bool AnubarakPursuedBySpikeTrigger::IsActive()
{
    return AnubarakEngaged(botAI) && bot->HasAura(SPELL_MARK);
}

bool AnubarakKiterNeedsProtectionTrigger::IsActive()
{
    return bot->getClass() == CLASS_PALADIN && AnubarakEngaged(botAI) && GetAnubarakKiterToProtect(bot) != nullptr;
}

bool AnubarakKiterNeedsFreedomTrigger::IsActive()
{
    return bot->getClass() == CLASS_PALADIN && AnubarakEngaged(botAI) && GetAnubarakKiterToFree(bot) != nullptr;
}

bool AnubarakHopEscortTrigger::IsActive() { return AnubarakHopEscortDue(botAI, bot); }

bool AnubarakRedirectThreatTrigger::IsActive() { return AnubarakRedirectDue(botAI, bot); }

bool AnubarakSpikeNearbyTrigger::IsActive()
{
    return AnubarakEngaged(botAI) && (AnubarakInSpikeDanger(bot) || AnubarakDodgeWalking(bot));
}

bool AnubarakBurrowerCastingShadowStrikeTrigger::IsActive()
{
    if (!AnubarakEngaged(botAI))
        return false;

    char const* areaStun = nullptr;
    Creature* caster = GetAnubarakShadowStrikeDuty(bot, &areaStun);
    if (!caster)
        return false;

    if (!AnubarakStrikeStopInMs(caster))
        return true;

    char const* interrupt = areaStun ? nullptr : AnubarakReadyInterrupt(bot, caster);
    float stop = 0.0f;
    return interrupt && !AnubarakSpellInReach(botAI, bot, caster, interrupt, stop);
}

bool AnubarakBurrowerCastingSubmergeTrigger::IsActive()
{
    return AnubarakEngaged(botAI) && GetAnubarakSubmergeDuty(bot);
}

bool AnubarakLeechingSwarmOnTankTrigger::IsActive() { return AnubarakSwarmTankDefensiveDue(botAI, bot); }

bool AnubarakRangedShouldSeedPermafrostTrigger::IsActive()
{
    return AnubarakEngaged(botAI) && PlayerbotAI::IsRangedDps(bot) && GetAnubarakSphereToShoot(bot);
}

bool AnubarakDpsTargetTrigger::IsActive()
{
    Unit* target = GetAnubarakDpsTarget(botAI);
    return target && (AI_VALUE(Unit*, "current target") != target || ToCPetOffPick(botAI, target));
}

bool AnubarakBurrowerNeedsAssistTankTrigger::IsActive() { return AnubarakBurrowerPickupDue(botAI, bot); }

bool AnubarakSideTankReadyTrigger::IsActive() { return AnubarakSideTankReadyDue(botAI, bot); }

bool AnubarakSideTankAreaThreatTrigger::IsActive()
{
    AnubarakSideTankAoe aoe;
    return AnubarakEngaged(botAI) && GetAnubarakSideTankAoe(botAI, aoe);
}

bool AnubarakCleaveBuffNearBurrowerTrigger::IsActive() { return GetAnubarakCleaveBuffToDrop(botAI) != nullptr; }

bool AnubarakSideTankNeedsDefensiveTrigger::IsActive() { return AnubarakSideTankDefensiveDue(botAI, bot); }

bool AnubarakColdSelfSaveTrigger::IsActive()
{
    return GetAnubarakColdSelfSave(botAI) || (AnubarakLeechingSwarmActive(botAI) && AnubarakColdBubbleUp(bot));
}

bool AnubarakSideTankDeadTrigger::IsActive()
{
    return AnubarakEngaged(botAI) && GetAnubarakBattleResTarget(botAI);
}

bool AnubarakGripFrostSphereTrigger::IsActive()
{
    AnubarakGripDuty duty;
    return AnubarakEngaged(botAI) && GetAnubarakGripDuty(bot, duty);
}

bool AnubarakScarabOnRaidTrigger::IsActive() { return AnubarakScarabPickupDue(botAI, bot); }

bool AnubarakEngagedByMainTankTrigger::IsActive() { return AnubarakMainTankHoldsBoss(botAI, bot); }

bool AnubarakPenetratingColdOnRaidTrigger::IsActive()
{
    return AnubarakEngaged(botAI) && PlayerbotAI::IsHeal(bot) && GetAnubarakPenetratingColdHealTarget(botAI);
}

bool AnubarakSwarmHealUrgentTrigger::IsActive()
{
    AnubarakSwarmHealPick const pick = GetAnubarakSwarmHealPick(botAI);
    return pick.target && pick.urgent;
}

bool AnubarakSwarmHealTrigger::IsActive()
{
    AnubarakSwarmHealPick const pick = GetAnubarakSwarmHealPick(botAI);
    return pick.target && !pick.urgent;
}

bool AnubarakAuraMasteryDueTrigger::IsActive() { return AnubarakAuraMasteryDue(botAI); }

bool AnubarakDivinePleaTrigger::IsActive() { return AnubarakDivinePleaDue(botAI); }

bool AnubarakInnervateHealerTrigger::IsActive() { return AnubarakInnervateHealerDue(botAI); }

bool AnubarakShadowfiendDueTrigger::IsActive() { return AnubarakShadowfiendDue(botAI); }

bool AnubarakManaTideDueTrigger::IsActive() { return AnubarakManaTideDue(botAI); }

bool AnubarakDemoralizeDueTrigger::IsActive() { return GetAnubarakDemoralizeTarget(botAI) != nullptr; }

bool AnubarakScarabKiteTrigger::IsActive()
{
    Position step;
    return GetAnubarakScarabKite(botAI, step);
}

bool AnubarakManaTopUpTrigger::IsActive() { return AnubarakManaTopUpDue(botAI); }

bool AnubarakLightJudgeDueTrigger::IsActive() { return AnubarakLightJudgeDue(botAI); }

bool AnubarakHealingStreamDueTrigger::IsActive() { return AnubarakHealingStreamDue(botAI); }
