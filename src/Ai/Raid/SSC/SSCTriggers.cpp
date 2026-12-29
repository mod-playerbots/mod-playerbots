/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SSCTriggers.h"
#include "EncounterHelpers.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "SSCActions.h"
#include "SSCHelpers.h"
#include "ThreatHelpers.h"

using namespace SscHelpers;
using namespace EncounterHelpers;

// Shared

bool SscNoEncounterInProgressTrigger::IsActive()
{
    return !IsEncounterInProgress(bot, SSC_MAP_ID);
}

bool SscClassRolesShouldBeAssignedTrigger::IsActive()
{
    return IsMechanicTrackerBot(bot, SSC_MAP_ID);
}

bool SscHunterShouldMisdirectTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    // Karathress's Misdirections start on Tidalvess, the first council member in the kill order.
    Unit* boss = GetEncounterBossId() == SscBosses::DATA_FATHOM_LORD_KARATHRESS ?
        GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_TIDALVESS) : GetEncounterBoss();
    return boss && boss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT;
}

// Trash

bool UnderbogColossusInToxicPoolTrigger::IsActive()
{
    return !IsEncounterInProgress(bot, SSC_MAP_ID) &&
        IsNearToxicPool(botAI, TOXIC_POOL_HAZARD_RADIUS);
}

bool GreyheartTidecallerWaterElementalTotemSpawnedTrigger::IsActive()
{
    if (IsEncounterInProgress(bot, SSC_MAP_ID) || !PlayerbotAI::IsDps(bot))
        return false;

    if (!FindThreatTarget(bot, "greyheart tidecaller"))
        return false;

    return GetWaterElementalTotem(botAI) && !IsSkullOnWaterElementalTotem(botAI);
}

// Hydross the Unstable <Duke of Currents>

bool HydrossTheUnstableShouldBeTankedByFrostTankTrigger::IsActiveInEncounter()
{
    return IsHydrossFrostTank(bot);
}

bool HydrossTheUnstableShouldBeTankedByNatureTankTrigger::IsActiveInEncounter()
{
    return IsHydrossNatureTank(bot);
}

bool HydrossTheUnstableRangedShouldSpreadInFrostPhaseTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* hydross = GetEncounterBoss();
    if (!hydross || !IsHydrossInFrostPhase(hydross))
        return false;

    Player* nearestPlayer = GetNearestPlayerInRadius(bot, HYDROSS_FROST_RANGED_SPREAD_DISTANCE);
    return nearestPlayer && !PlayerbotAI::IsTank(nearestPlayer);
}

bool HydrossTheUnstableShouldMisdirectUponPhaseChangeTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    Unit* hydross = GetEncounterBoss();
    if (!hydross)
        return false;

    return IsHydrossInFrostPhase(hydross) ? HasNoMarkOfHydross(bot) : HasNoMarkOfCorruption(bot);
}

bool HydrossTheUnstableDpsHoldIsActiveTrigger::IsActiveInEncounter()
{
    Unit* hydross = GetEncounterBoss();
    if (!hydross)
        return false;

    // Each phase tank stops attacking for its entire off-phase, but never in its assigned phase.
    bool const isFrostPhase = IsHydrossInFrostPhase(hydross);
    if (IsHydrossFrostTank(bot))
        return !isFrostPhase;
    if (IsHydrossNatureTank(bot))
        return isFrostPhase;

    HydrossDpsHoldWindow const window = GetHydrossDpsHoldWindow(hydross);
    if (window == HydrossDpsHoldWindow::None)
        return false;

    // Add tanks are held off Hydross only, in both windows.
    if (IsHydrossAddTank(bot))
        return true;

    // Hunters aren't stopped after a phase change so they can use Misdirection.
    return window == HydrossDpsHoldWindow::BeforePhaseChange || bot->getClass() != CLASS_HUNTER;
}

bool HydrossTheUnstableShouldManagePhaseTimersTrigger::IsActiveInEncounter()
{
    return IsMechanicTrackerBot(bot, SSC_MAP_ID);
}

bool HydrossTheUnstableShouldManagePetAggressionTrigger::IsActiveInEncounter()
{
    if (!HasControllableMinion(bot))
        return false;

    Unit* hydross = GetEncounterBoss();
    return hydross && IsMinionStanceWrongForHold(bot, IsHydrossPetHoldActive(hydross));
}

// The Lurker Below

bool TheLurkerBelowSpoutIsActiveTrigger::IsActiveInEncounter()
{
    Unit* lurker = GetEncounterBoss();
    return lurker && IsLurkerSpouting(lurker);
}

bool TheLurkerBelowShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* lurker = GetEncounterBoss();
    if (!lurker || !IsLurkerSurfacedAndCalm(lurker))
        return false;

    return PlayerbotAI::IsMainTank(bot);
}

bool TheLurkerBelowRangedShouldSpreadTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* lurker = GetEncounterBoss();
    return lurker && IsLurkerSurfacedAndCalm(lurker);
}

bool TheLurkerBelowGuardiansShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* lurker = GetEncounterBoss();
    if (!lurker || lurker->getStandState() != UNIT_STAND_STATE_SUBMERGED)
        return false;

    return GetLurkerGuardianTankIndex(botAI) >= 0;
}

// ReachMeleeAction can't cross the water to an Ambusher or back, so use a direct move to land.
bool TheLurkerBelowMeleeCannotReachTargetTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot))
        return false;

    if (bot->IsNonMeleeSpellCast(false))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || bot->IsWithinMeleeRange(target))
        return false;

    Unit* lurker = GetEncounterBoss();
    if (!lurker || IsLurkerSpouting(lurker))
        return false;

    if (!bot->isMoving())
        return true;

    return target == lurker &&
        AI_VALUE(LastMovement&, "last movement").priority < MovementPriority::MOVEMENT_FORCED;
}

// Bots have big problems with water and can "fall" under the surface when crossing between islets.
bool TheLurkerBelowMeleeInWaterTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot))
        return false;

    if (bot->GetLiquidData().Status == LIQUID_MAP_NO_WATER)
        return false;

    Unit* lurker = GetEncounterBoss();
    if (!lurker || IsLurkerSpouting(lurker))
        return false;

    if (IsDryGround(bot, bot->GetPositionX(), bot->GetPositionY()))
        return false;

    return !PlayerbotAI::IsMainTank(bot);
}

// Leotheras the Blind

bool LeotherasTheBlindRangedShouldSpreadUponPullTrigger::IsActive()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    if (bot->GetExactDist(LEOTHERAS_SPAWN_POSITION) > LEOTHERAS_SEARCH_DISTANCE)
        return false;

    if (!FindThreatTarget(bot, "greyheart spellbinder"))
        return false;

    return GetNearestPlayerInRadius(bot, LEOTHERAS_RANGED_SPREAD_DISTANCE);
}

bool LeotherasTheBlindWarlockShouldTankDemonFormTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_WARLOCK)
        return false;

    if (HasInnerDemon(bot) || !GetLeotherasDemonOrShadow(botAI))
        return false;

    return IsLeotherasWarlockTank(bot);
}

bool LeotherasTheBlindRangedShouldKeepDistanceTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* leotheras = GetLeotheras(botAI);
    if (!leotheras || IsSpellbinderPhase(leotheras))
        return false;

    if (IsLeotherasChannelingWhirlwind(leotheras))
        return false;

    return GetLeotherasHumanoidToAvoid(botAI) || GetChaosBlastTargetToAvoid(botAI);
}

bool LeotherasTheBlindChannelingWhirlwindTrigger::IsActiveInEncounter()
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    Unit* leotheras = GetLeotheras(botAI);
    if (!IsLeotherasChannelingWhirlwind(leotheras))
        return false;

    if (HasInnerDemon(bot))
        return false;

    return bot->GetExactDist2d(leotheras) < LEOTHERAS_WHIRLWIND_CLEARANCE;
}

bool LeotherasTheBlindTooManyChaosBlastStacksTrigger::IsActiveInEncounter()
{
    if (PlayerbotAI::IsRanged(bot))
        return false;

    if (!HasTooManyChaosBlastStacks(bot))
        return false;

    Creature* leotherasDemon = GetLeotherasDemonOrShadow(botAI);
    if (!leotherasDemon || leotherasDemon->GetVictim() == bot)
        return false;

    if (bot->getClass() == CLASS_ROGUE &&
        !bot->GetSpellHistory()->HasCooldown(Id(SscSpells::SPELL_CLOAK_OF_SHADOWS)))
    {
        return true;
    }

    return GetDemonTargetToAvoid(bot, leotherasDemon);
}

bool LeotherasTheBlindInnerDemonHasAwakenedTrigger::IsActiveInEncounter()
{
    return HasInnerDemon(bot);
}

bool LeotherasTheBlindShouldFocusBossInFinalPhaseTrigger::IsActiveInEncounter()
{
    if (HasInnerDemon(bot) || !IsLeotherasFinalPhase(botAI))
        return false;

    return !IsLeotherasWarlockTank(bot);
}

bool LeotherasTheBlindShouldSeparateBossFromDemonTrigger::IsActiveInEncounter()
{
    if (PlayerbotAI::IsHeal(bot))
        return false;

    if (HasInnerDemon(bot) || !GetShadowTargetToSeparateFrom(botAI))
        return false;

    return !IsLeotherasWarlockTank(bot);
}

bool LeotherasTheBlindHunterShouldMisdirectDemonFormTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    if (HasInnerDemon(bot))
        return false;

    return GetLeotherasDemonOrShadow(botAI);
}

bool LeotherasTheBlindDpsHoldIsActiveTrigger::IsActiveInEncounter()
{
    if (HasInnerDemon(bot))
        return false;

    Unit* leotheras = GetLeotheras(botAI);
    return leotheras && IsLeotherasDpsHoldActive(botAI, leotheras);
}

bool LeotherasTheBlindShouldManageDpsHoldTimersTrigger::IsActiveInEncounter()
{
    return IsMechanicTrackerBot(bot, SSC_MAP_ID) && GetLeotheras(botAI);
}

bool LeotherasTheBlindShouldManagePetAggressionTrigger::IsActiveInEncounter()
{
    if (!HasControllableMinion(bot))
        return false;

    Unit* leotheras = GetLeotheras(botAI);
    return leotheras &&
        IsMinionStanceWrongForHold(bot, IsLeotherasPetHoldActive(botAI, leotheras));
}

bool LeotherasTheBlindPetShouldSwitchTargetTrigger::IsActiveInEncounter()
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet || !pet->IsAlive() || pet->HasReactState(REACT_PASSIVE))
        return false;

    Unit* target = GetLeotherasPetTarget(botAI, pet);
    return target && pet->GetVictim() != target;
}

// Fathom-Lord Karathress

bool FathomLordKarathressTargetsShouldBeTankedTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsTank(bot);
}

bool FathomLordKarathressCaribdisTankHealerShouldPositionTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsHeal(bot))
        return false;

    if (!GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_CARIBDIS))
        return false;

    return PlayerbotAI::IsAssistHealOfIndex(bot, 0, true);
}

// The "party member to heal" value can pick a player out of healing range. The Caribdis tank
// healer doesn't move to reach its heal targets, so it can get stuck on a badly hurt player it
// can't reach and never heal the Caribdis tank. This gives it a fallback heal on that tank.
bool FathomLordKarathressCaribdisTankShouldBeHealedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsHeal(bot) || !PlayerbotAI::IsAssistHealOfIndex(bot, 0, true))
        return false;

    Player* tank = GetCaribdisTank(bot);
    return tank && tank->GetHealthPct() < CARIBDIS_TANK_HEAL_PCT;
}

bool FathomLordKarathressShouldAssignDpsPriorityTrigger::IsActiveInEncounter()
{
    if (PlayerbotAI::IsDps(bot))
        return true;

    if (PlayerbotAI::IsHeal(bot))
        return false;

    if (PlayerbotAI::IsAssistTankOfIndex(bot, 0, false))
        return !GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_CARIBDIS);

    if (PlayerbotAI::IsAssistTankOfIndex(bot, 1, false))
        return !GetSharkkisTankTarget(botAI);

    if (PlayerbotAI::IsAssistTankOfIndex(bot, 2, false))
        return !GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_TIDALVESS);

    return false;
}

bool FathomLordKarathressDpsHoldIsActiveTrigger::IsActiveInEncounter()
{
    return IsKarathressStartDpsHoldActive(bot);
}

bool FathomLordKarathressShouldManageDpsTimerTrigger::IsActiveInEncounter()
{
    SscInstanceState const* state = FindSscState(bot->GetInstanceId());
    if (state && state->karathressDpsHoldStartMs)
        return false;

    return IsMechanicTrackerBot(bot, SSC_MAP_ID);
}

bool FathomLordKarathressShouldManagePetAggressionTrigger::IsActiveInEncounter()
{
    if (!HasControllableMinion(bot))
        return false;

    return IsMinionStanceWrongForHold(bot, IsKarathressPetHoldActive(bot));
}

bool FathomLordKarathressPetShouldSwitchTargetTrigger::IsActiveInEncounter()
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet || !pet->IsAlive() ||
        (pet->HasReactState(REACT_PASSIVE) && !IsKarathressPetHoldActive(bot)))
    {
        return false;
    }

    Unit* target = GetKarathressPetTarget(botAI, pet);
    return target && pet->GetVictim() != target;
}

bool FathomLordKarathressRangedShouldSpreadTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* caribdis = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_CARIBDIS);
    if (!caribdis || bot->GetDistance(caribdis) >= CARIBDIS_CYCLONE_SUMMON_RANGE)
        return false;

    return GetNearestPlayerInRadius(bot, CARIBDIS_RANGED_SPREAD_DISTANCE);
}

bool FathomLordKarathressStuckMidairAfterCycloneTrigger::IsActiveInEncounter()
{
    if (bot->HasAura(Id(SscSpells::SPELL_CYCLONE)))
        return false;

    if (bot->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_CONTROLLED) != EFFECT_MOTION_TYPE &&
        !bot->movespline->Finalized())
    {
        return false;
    }

    float const floorZ = bot->GetMapHeight(
        bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), true, MAX_FALL_DISTANCE);
    return floorZ > INVALID_HEIGHT && bot->GetPositionZ() - floorZ > CARIBDIS_CYCLONE_DROP_HEIGHT;
}

bool FathomLordKarathressStrandedOnPillarLedgeTrigger::IsActiveInEncounter()
{
    return !bot->HasAura(Id(SscSpells::SPELL_CYCLONE)) && GetKarathressLedgePillar(bot);
}

// Morogrim Tidewalker

bool MorogrimTidewalkerShouldBeTankedTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsTank(bot) && PlayerbotAI::IsMainTank(bot);
}

bool MorogrimTidewalkerRangedShouldStackTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* tidewalker = GetEncounterBoss();
    if (!tidewalker || tidewalker->GetHealthPct() > TIDEWALKER_PHASE_2_MOVE_HEALTH_PCT)
        return false;

    return bot->GetExactDist(GetTidewalkerStackPoint(bot, *tidewalker)) >
        TIDEWALKER_RANGED_STACK_RADIUS;
}

bool MorogrimTidewalkerTooFarFromBossTrigger::IsActiveInEncounter()
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    Unit* tidewalker = GetEncounterBoss();
    return tidewalker && tidewalker->GetHealthPct() > TIDEWALKER_PHASE_2_MOVE_HEALTH_PCT &&
        bot->GetExactDist(tidewalker) >= TIDEWALKER_MAX_DISTANCE_FROM_BOSS;
}

// Lady Vashj <Coilfang Matron>

bool LadyVashjShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj)
        return false;

    int8 const phase = GetLadyVashjPhase(vashj);
    return (phase == 1 || phase == 3) && PlayerbotAI::IsMainTank(bot);
}

bool LadyVashjRangedShouldSpreadInPhase1Trigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot) || HasVashjStaticCharge(bot))
        return false;

    Action* spreadAction = context->GetAction("lady vashj phase 1 spread ranged in arc");
    if (!spreadAction || static_cast<LadyVashjPhase1SpreadRangedInArcAction*>(
            spreadAction)->HasReachedRangedPosition())
    {
        return false;
    }

    Unit* vashj = GetEncounterBoss();
    return vashj && GetLadyVashjPhase(vashj) == 1;
}

bool LadyVashjStationSlotsNeedHoldersTrigger::IsActiveInEncounter()
{
    if (!IsMechanicTrackerBot(bot, SSC_MAP_ID))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 2)
        return false;

    return HasVashjStationVacancy(bot);
}

bool LadyVashjShouldHoldStationInPhase2Trigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    if (!GetVashjStationPositionToReturnTo(bot, AI_VALUE(Unit*, "current target")))
        return false;

    if (HasVashjStaticCharge(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    return vashj && GetLadyVashjPhase(vashj) == 2;
}

bool LadyVashjRangedShouldPositionInPhase3Trigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsCaster(bot) || HasVashjStaticCharge(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 3)
        return false;

    if (!IsOnVashjDais(bot->GetPositionX(), bot->GetPositionY(), 0.0f, 0.0f))
        return false;

    return IsVashjPhase3RangedTooClose(bot, vashj);
}

// When a bot has no target in LoS, it usually switches to its non-combat engine and follows its
// master. In lieu of follow, this trigger enables the raid action to send a bot back toward Vashj.
bool LadyVashjOutOfSightInPhase3Trigger::IsActiveInEncounter()
{
    if (AI_VALUE(Unit*, "current target") || HasVashjStaticCharge(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    return vashj && GetLadyVashjPhase(vashj) == 3 && !bot->IsWithinLOSInMap(vashj);
}

bool LadyVashjMainTankNeedsGroundingShamanTrigger::IsActiveInEncounter()
{
    if (!IsMechanicTrackerBot(bot, SSC_MAP_ID))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj)
        return false;

    int8 const phase = GetLadyVashjPhase(vashj);
    return (phase == 1 || phase == 3) && !GetVashjGroundingShaman(bot);
}

bool LadyVashjShamanShouldGroundShockBlastTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_SHAMAN || GetVashjGroundingShaman(bot) != bot)
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj)
        return false;

    int8 const phase = GetLadyVashjPhase(vashj);
    return phase == 1 || phase == 3;
}

bool LadyVashjStaticChargeOnGroupMemberTrigger::IsActiveInEncounter()
{
    Unit* vashj = GetEncounterBoss();
    return vashj && IsInVashjStaticChargeReach(bot, vashj);
}

bool LadyVashjShouldAssignTargetPriorityTrigger::IsActiveInEncounter()
{
    Unit* vashj = GetEncounterBoss();
    if (!vashj)
        return false;

    int8 const phase = GetLadyVashjPhase(vashj);
    return phase == 2 || phase == 3;
}

// Not gated on BotCheatMask, because none of the strategy's positions work unless tanks can hold
// the Striders.
bool LadyVashjTankNeedsFearWardTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot) || bot->HasAura(Id(SscSpells::SPELL_FEAR_WARD)))
        return false;

    return FindThreatTarget(bot, "coilfang strider");
}

bool LadyVashjCoilfangStriderShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* strider = AI_VALUE(Unit*, "current target");
    if (!strider || strider->GetEntry() != Id(SscNpcs::NPC_COILFANG_STRIDER))
        return false;

    Unit* vashj = GetEncounterBoss();
    return vashj && ShouldPositionVashjStrider(bot, strider, vashj, GetLadyVashjPhase(vashj));
}

bool LadyVashjCoilfangEliteShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* elite = AI_VALUE(Unit*, "current target");
    if (!elite || elite->GetEntry() != Id(SscNpcs::NPC_COILFANG_ELITE) || elite->GetVictim() != bot)
        return false;

    if (elite->GetExactDist2d(GetVashjEliteTankPosition(*elite)) <= VASHJ_ADD_TANK_ARRIVAL_DISTANCE)
        return false;

    Unit* vashj = GetEncounterBoss();
    return vashj && GetLadyVashjPhase(vashj) == 2;
}

// Idle means not on an Elite, a Strider, or an Enchanted Elemental near Vashj.
bool LadyVashjTankIsIdleAwayFromTheMiddleTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 2 ||
        bot->GetExactDist(vashj) < VASHJ_IDLE_TANK_DISTANCE)
    {
        return false;
    }

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return true;

    switch (target->GetEntry())
    {
        case Id(SscNpcs::NPC_COILFANG_ELITE):
        case Id(SscNpcs::NPC_COILFANG_STRIDER):
            return false;
        case Id(SscNpcs::NPC_ENCHANTED_ELEMENTAL):
            return vashj->GetExactDist2d(target) > VASHJ_ENCHANTED_NEAR_HER_DISTANCE;
        default:
            return true;
    }
}

bool LadyVashjTaintedElementalNeedsLooterTrigger::IsActiveInEncounter()
{
    if (!IsMechanicTrackerBot(bot, SSC_MAP_ID))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 2)
        return false;

    Unit* tainted = FindThreatTarget(bot, "tainted elemental");
    if (!tainted)
        return false;

    SscInstanceState const* state = FindSscState(bot->GetInstanceId());
    if (!state || !state->vashjTaintedCoreLooter ||
        state->vashjTaintedCoreLooter->tainted != tainted->GetGUID())
    {
        return true;
    }

    Player* looter = ObjectAccessor::GetPlayer(*bot, state->vashjTaintedCoreLooter->looter);
    return !looter || !looter->IsAlive();
}

bool LadyVashjShouldAttackTaintedElementalTrigger::IsActiveInEncounter()
{
    if (!GetTaintedElementalToKill(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    return vashj && GetLadyVashjPhase(vashj) == 2;
}

bool LadyVashjTaintedCoreLooterTrigger::IsActiveInEncounter()
{
    if (!IsDesignatedCoreLooter(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 2)
        return false;

    Creature* tainted = GetAssignedTaintedElemental(bot);
    if (!IsTaintedCoreStillToLoot(tainted))
        return false;

    return !tainted->IsAlive() || bot->GetDistance(tainted) > VASHJ_CORE_LOOT_RANGE;
}

bool LadyVashjCorePassingChainMemberTrigger::IsActiveInEncounter()
{
    VashjCorePassingChain const* chain = GetVashjCorePassingChain(bot);
    if (!chain || chain->failed)
        return false;

    int8 const index = GetVashjCoreCatcherIndex(*chain, bot);
    if (index < 0 && chain->originBot != bot->GetGUID())
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 2)
        return false;

    if (HasTaintedCore(bot))
        return true;

    if (index < 0)
        return false;

    VashjCoreCatcher const& catcher = chain->catchers[index];
    if (catcher.arrived &&
        bot->GetExactDist2d(catcher.position) <= GetVashjCorePositionArrivalDistance(*chain, index))
    {
        return false;
    }

    return IsVashjCoreCatcherActive(bot, *chain, index);
}

bool LadyVashjShouldDestroyTaintedCoreTrigger::IsActiveInEncounter()
{
    if (!HasTaintedCore(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    int8 const phase = GetLadyVashjPhase(vashj);
    if (phase == 3)
        return true;

    if (phase != 2)
        return false;

    VashjCorePassingChain const* chain = GetVashjCorePassingChain(bot);
    if (chain && chain->failed)
        return true;

    Creature* nextTainted = GetAssignedTaintedElemental(bot);
    return nextTainted && !nextTainted->IsAlive() && GetTaintedCoreLootSlot(nextTainted) >= 0;
}

// Pets are held only in phase 2, so the trigger waits for it and keeps running in phase 3 to
// restore stances. Without the phase 1 gate, a pet its owner set passive would count as wrong and
// run the action all through phase 1.
bool LadyVashjShouldManagePetAggressionTrigger::IsActiveInEncounter()
{
    if (!HasControllableMinion(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) == 1)
        return false;

    return IsMinionStanceWrongForHold(bot, ShouldVashjPetsBePassive(botAI, vashj));
}

bool LadyVashjPetShouldSwitchTargetTrigger::IsActiveInEncounter()
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet || !pet->IsAlive() || pet->HasReactState(REACT_PASSIVE))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj)
        return false;

    int8 const phase = GetLadyVashjPhase(vashj);
    if (phase != 2 && phase != 3)
        return false;

    Unit* target = GetVashjPetTarget(botAI, pet, vashj);
    return target && pet->GetVictim() != target;
}

// Bots attacking Sporebats tend to climb into the air, sometimes onto the ceiling pipes. I have
// not been able to figure out what causes it, but this action prevents them from doing it.
bool LadyVashjBotAboveTheGroundTrigger::IsActiveInEncounter()
{
    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 3)
        return false;

    float const floorZ = bot->GetMapHeight(
        bot->GetPositionX(), bot->GetPositionY(), VASHJ_PLATFORM_CENTER_POSITION.GetPositionZ());
    return floorZ > INVALID_HEIGHT && bot->GetPositionZ() - floorZ > VASHJ_ABOVE_GROUND_HEIGHT;
}

// This trigger covers everybody in phase 3 except "ring melee" (see IsVashjRingMelee), who have
// their own trigger below.
bool LadyVashjBotInToxicSporesTrigger::IsActiveInEncounter()
{
    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 3 || IsVashjRingMelee(bot, vashj))
        return false;

    bool const isTanking = vashj->GetVictim() == bot;

    if (!isTanking && bot->isMoving() && CanWalkThroughToxicSpores(bot))
        return false;

    float const radius = isTanking ? TOXIC_SPORES_TANK_CLEARANCE : TOXIC_SPORES_CLEARANCE;
    return IsNearToxicSpores(botAI, radius);
}

// For ring melee within 10 yd of a Toxic Spore pool, unless they're already in melee range at a
// position that is at least 7.5 yd from every pool.
bool LadyVashjMeleeNearToxicSporesTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMelee(bot) || PlayerbotAI::IsTank(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 3 || !IsVashjRingMelee(bot, vashj) ||
        !IsNearToxicSpores(botAI, TOXIC_SPORES_MELEE_CONTROL_RADIUS))
    {
        return false;
    }

    return !IsInMeleeRangeClearOfSpores(
        bot, AI_VALUE(Unit*, "current target"), GetToxicSporePositions(botAI),
        TOXIC_SPORES_CLEARANCE);
}

bool LadyVashjRangedReachBlockedByToxicSporesTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsCaster(bot))
        return false;

    Unit* vashj = GetEncounterBoss();
    if (!vashj || GetLadyVashjPhase(vashj) != 3)
        return false;

    Unit* target;
    float range;
    return GetVashjReachBlockedBySpores(botAI, target, range);
}

bool LadyVashjEntangleOnMeleeTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_PALADIN ||
        bot->GetSpellHistory()->HasCooldown(Id(SscSpells::SPELL_HAND_OF_FREEDOM)))
    {
        return false;
    }

    Unit* vashj = GetEncounterBoss();
    return vashj && GetVashjHandOfFreedomTarget(botAI, vashj);
}

bool LadyVashjStaticChargeOnRogueTrigger::IsActiveInEncounter()
{
    return bot->getClass() == CLASS_ROGUE && HasVashjStaticCharge(bot) &&
        !bot->GetSpellHistory()->HasCooldown(Id(SscSpells::SPELL_CLOAK_OF_SHADOWS));
}
