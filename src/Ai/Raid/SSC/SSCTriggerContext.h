/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SSCTRIGGERCONTEXT_H
#define PLAYERBOTS_SSCTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "SSCTriggers.h"

class RaidSscTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidSscTriggerContext()
    {
        // Shared
        Register<SscNoEncounterInProgressTrigger>("ssc no encounter in progress");
        Register<SscClassRolesShouldBeAssignedTrigger>("ssc class roles should be assigned");

        // Trash
        Register<UnderbogColossusInToxicPoolTrigger>("underbog colossus in toxic pool");
        Register<GreyheartTidecallerWaterElementalTotemSpawnedTrigger>(
            "greyheart tidecaller water elemental totem spawned");

        // Hydross the Unstable <Duke of Currents>
        Register<HydrossTheUnstableShouldBeTankedByFrostTankTrigger>(
            "hydross the unstable should be tanked by frost tank");
        Register<HydrossTheUnstableShouldBeTankedByNatureTankTrigger>(
            "hydross the unstable should be tanked by nature tank");
        Register<HydrossTheUnstableRangedShouldSpreadInFrostPhaseTrigger>(
            "hydross the unstable ranged should spread in frost phase");
        Register<HydrossTheUnstableShouldMisdirectUponPhaseChangeTrigger>(
            "hydross the unstable should misdirect upon phase change");
        Register<HydrossTheUnstableDpsHoldIsActiveTrigger>(
            "hydross the unstable dps hold is active");
        Register<HydrossTheUnstableShouldManagePhaseTimersTrigger>(
            "hydross the unstable should manage phase timers");
        Register<HydrossTheUnstableShouldManagePetAggressionTrigger>(
            "hydross the unstable should manage pet aggression");

        // The Lurker Below
        Register<TheLurkerBelowSpoutIsActiveTrigger>("the lurker below spout is active");
        Register<TheLurkerBelowShouldBeTankedTrigger>("the lurker below should be tanked");
        Register<TheLurkerBelowRangedShouldSpreadTrigger>("the lurker below ranged should spread");
        Register<TheLurkerBelowGuardiansShouldBeTankedTrigger>(
            "the lurker below guardians should be tanked");
        Register<TheLurkerBelowMeleeCannotReachTargetTrigger>(
            "the lurker below melee cannot reach target");
        Register<TheLurkerBelowMeleeInWaterTrigger>("the lurker below melee in water");

        // Leotheras the Blind
        Register<LeotherasTheBlindRangedShouldSpreadUponPullTrigger>(
            "leotheras the blind ranged should spread upon pull");
        Register<LeotherasTheBlindWarlockShouldTankDemonFormTrigger>(
            "leotheras the blind warlock should tank demon form");
        Register<LeotherasTheBlindRangedShouldKeepDistanceTrigger>(
            "leotheras the blind ranged should keep distance");
        Register<LeotherasTheBlindChannelingWhirlwindTrigger>(
            "leotheras the blind channeling whirlwind");
        Register<LeotherasTheBlindTooManyChaosBlastStacksTrigger>(
            "leotheras the blind too many chaos blast stacks");
        Register<LeotherasTheBlindInnerDemonHasAwakenedTrigger>(
            "leotheras the blind inner demon has awakened");
        Register<LeotherasTheBlindShouldFocusBossInFinalPhaseTrigger>(
            "leotheras the blind should focus boss in final phase");
        Register<LeotherasTheBlindShouldSeparateBossFromDemonTrigger>(
            "leotheras the blind should separate boss from demon");
        Register<LeotherasTheBlindHunterShouldMisdirectDemonFormTrigger>(
            "leotheras the blind hunter should misdirect demon form");
        Register<LeotherasTheBlindDpsHoldIsActiveTrigger>("leotheras the blind dps hold is active");
        Register<LeotherasTheBlindShouldManageDpsHoldTimersTrigger>(
            "leotheras the blind should manage dps hold timers");
        Register<LeotherasTheBlindShouldManagePetAggressionTrigger>(
            "leotheras the blind should manage pet aggression");
        Register<LeotherasTheBlindPetShouldSwitchTargetTrigger>(
            "leotheras the blind pet should switch target");

        // Fathom-Lord Karathress
        Register<FathomLordKarathressTargetsShouldBeTankedTrigger>(
            "fathom-lord karathress targets should be tanked");
        Register<FathomLordKarathressCaribdisTankHealerShouldPositionTrigger>(
            "fathom-lord karathress caribdis tank healer should position");
        Register<FathomLordKarathressCaribdisTankShouldBeHealedTrigger>(
            "fathom-lord karathress caribdis tank should be healed");
        RegisterNamed<SscHunterShouldMisdirectTrigger>(
            "fathom-lord karathress hunter should misdirect",
            SscHelpers::SscBosses::DATA_FATHOM_LORD_KARATHRESS);
        Register<FathomLordKarathressShouldAssignDpsPriorityTrigger>(
            "fathom-lord karathress should assign dps priority");
        Register<FathomLordKarathressDpsHoldIsActiveTrigger>(
            "fathom-lord karathress dps hold is active");
        Register<FathomLordKarathressShouldManageDpsTimerTrigger>(
            "fathom-lord karathress should manage dps timer");
        Register<FathomLordKarathressShouldManagePetAggressionTrigger>(
            "fathom-lord karathress should manage pet aggression");
        Register<FathomLordKarathressPetShouldSwitchTargetTrigger>(
            "fathom-lord karathress pet should switch target");
        Register<FathomLordKarathressRangedShouldSpreadTrigger>(
            "fathom-lord karathress ranged should spread");
        Register<FathomLordKarathressStuckMidairAfterCycloneTrigger>(
            "fathom-lord karathress stuck midair after cyclone");
        Register<FathomLordKarathressStrandedOnPillarLedgeTrigger>(
            "fathom-lord karathress stranded on pillar ledge");

        // Morogrim Tidewalker
        Register<MorogrimTidewalkerShouldBeTankedTrigger>("morogrim tidewalker should be tanked");
        Register<MorogrimTidewalkerRangedShouldStackTrigger>(
            "morogrim tidewalker ranged should stack");
        Register<MorogrimTidewalkerTooFarFromBossTrigger>("morogrim tidewalker too far from boss");
        RegisterNamed<SscHunterShouldMisdirectTrigger>(
            "morogrim tidewalker hunter should misdirect",
            SscHelpers::SscBosses::DATA_MOROGRIM_TIDEWALKER);

        // Lady Vashj <Coilfang Matron>
        Register<LadyVashjShouldBeTankedTrigger>("lady vashj should be tanked");
        Register<LadyVashjRangedShouldSpreadInPhase1Trigger>(
            "lady vashj ranged should spread in phase 1");
        Register<LadyVashjStationSlotsNeedHoldersTrigger>("lady vashj station slots need holders");
        Register<LadyVashjShouldHoldStationInPhase2Trigger>(
            "lady vashj should hold station in phase 2");
        Register<LadyVashjRangedShouldPositionInPhase3Trigger>(
            "lady vashj ranged should position in phase 3");
        Register<LadyVashjOutOfSightInPhase3Trigger>("lady vashj out of sight in phase 3");
        Register<LadyVashjMainTankNeedsGroundingShamanTrigger>(
            "lady vashj main tank needs grounding shaman");
        Register<LadyVashjShamanShouldGroundShockBlastTrigger>(
            "lady vashj shaman should ground shock blast");
        Register<LadyVashjStaticChargeOnGroupMemberTrigger>(
            "lady vashj static charge on group member");
        RegisterNamed<SscHunterShouldMisdirectTrigger>(
            "lady vashj hunter should misdirect", SscHelpers::SscBosses::DATA_LADY_VASHJ);
        Register<LadyVashjShouldAssignTargetPriorityTrigger>(
            "lady vashj should assign target priority");
        Register<LadyVashjTankNeedsFearWardTrigger>("lady vashj tank needs fear ward");
        Register<LadyVashjCoilfangStriderShouldBeTankedTrigger>(
            "lady vashj coilfang strider should be tanked");
        Register<LadyVashjCoilfangEliteShouldBeTankedTrigger>(
            "lady vashj coilfang elite should be tanked");
        Register<LadyVashjTankIsIdleAwayFromTheMiddleTrigger>(
            "lady vashj tank is idle away from the middle");
        Register<LadyVashjTaintedElementalNeedsLooterTrigger>(
            "lady vashj tainted elemental needs looter");
        Register<LadyVashjShouldAttackTaintedElementalTrigger>(
            "lady vashj should attack tainted elemental");
        Register<LadyVashjTaintedCoreLooterTrigger>("lady vashj tainted core looter");
        Register<LadyVashjCorePassingChainMemberTrigger>("lady vashj core passing chain member");
        Register<LadyVashjShouldDestroyTaintedCoreTrigger>(
            "lady vashj should destroy tainted core");
        Register<LadyVashjShouldManagePetAggressionTrigger>(
            "lady vashj should manage pet aggression");
        Register<LadyVashjPetShouldSwitchTargetTrigger>("lady vashj pet should switch target");
        Register<LadyVashjBotAboveTheGroundTrigger>("lady vashj bot above the ground");
        Register<LadyVashjBotInToxicSporesTrigger>("lady vashj bot in toxic spores");
        Register<LadyVashjMeleeNearToxicSporesTrigger>("lady vashj melee near toxic spores");
        Register<LadyVashjRangedReachBlockedByToxicSporesTrigger>(
            "lady vashj ranged reach blocked by toxic spores");
        Register<LadyVashjEntangleOnMeleeTrigger>("lady vashj entangle on melee");
        Register<LadyVashjStaticChargeOnRogueTrigger>("lady vashj static charge on rogue");
    }
};

#endif
