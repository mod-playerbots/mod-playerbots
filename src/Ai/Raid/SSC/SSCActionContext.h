/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SSCACTIONCONTEXT_H
#define PLAYERBOTS_SSCACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "SSCActions.h"

class RaidSscActionContext : public NamedObjectContext<Action>
{
public:
    RaidSscActionContext()
    {
        // Shared
        Register<SscResetEncounterStatesAction>("ssc reset encounter states");
        Register<SscAssignClassRolesAction>("ssc assign class roles");

        // Trash
        Register<UnderbogColossusEscapeToxicPoolAction>("underbog colossus escape toxic pool");
        Register<GreyheartTidecallerMarkWaterElementalTotemAction>(
            "greyheart tidecaller mark water elemental totem");

        // Hydross the Unstable <Duke of Currents>
        RegisterNamed<HydrossTheUnstablePositionAndSwapTanksAction>(
            "hydross the unstable position frost tank", true);
        RegisterNamed<HydrossTheUnstablePositionAndSwapTanksAction>(
            "hydross the unstable position nature tank", false);
        RegisterNamed<SscSpreadRangedAction>(
            "hydross the unstable frost phase spread ranged",
            SscHelpers::HYDROSS_FROST_RANGED_SPREAD_DISTANCE);
        Register<HydrossTheUnstableMisdirectToTankAction>("hydross the unstable misdirect to tank");
        Register<HydrossTheUnstableStopAttackingAction>("hydross the unstable stop attacking");
        Register<HydrossTheUnstableSelectTargetForHoldAction>(
            "hydross the unstable select target for hold");
        Register<HydrossTheUnstableManagePhaseTimersAction>(
            "hydross the unstable manage phase timers");
        Register<HydrossTheUnstableSetPetStanceAction>("hydross the unstable set pet stance");

        // The Lurker Below
        Register<TheLurkerBelowRunAroundBehindBossAction>(
            "the lurker below run around behind boss");
        Register<TheLurkerBelowPositionMainTankAction>("the lurker below position main tank");
        Register<TheLurkerBelowSpreadRangedInArcAction>("the lurker below spread ranged in arc");
        Register<TheLurkerBelowTanksPickUpGuardiansAction>(
            "the lurker below tanks pick up guardians");
        Register<TheLurkerBelowMeleeMoveDirectlyToTargetAction>(
            "the lurker below melee move directly to target");
        Register<TheLurkerBelowMeleeGetOutOfWaterAction>("the lurker below melee get out of water");

        // Leotheras the Blind
        RegisterNamed<SscSpreadRangedAction>(
            "leotheras the blind spread ranged upon pull",
            SscHelpers::LEOTHERAS_RANGED_SPREAD_DISTANCE);
        Register<LeotherasTheBlindWarlockTankAttackDemonFormAction>(
            "leotheras the blind warlock tank attack demon form");
        Register<LeotherasTheBlindRangedKeepDistanceAction>(
            "leotheras the blind ranged keep distance");
        Register<LeotherasTheBlindRunAwayFromWhirlwindAction>(
            "leotheras the blind run away from whirlwind");
        Register<LeotherasTheBlindMeleeRunFromChaosBlastAction>(
            "leotheras the blind melee run from chaos blast");
        Register<LeotherasTheBlindDestroyInnerDemonAction>(
            "leotheras the blind destroy inner demon");
        Register<LeotherasTheBlindFinalPhaseAttackBossAction>(
            "leotheras the blind final phase attack boss");
        Register<LeotherasTheBlindFinalPhaseSeparateBossFromDemonAction>(
            "leotheras the blind final phase separate boss from demon");
        Register<LeotherasTheBlindMisdirectDemonFormToTankAction>(
            "leotheras the blind misdirect demon form to tank");
        RegisterNamed<SscStopAttackingAction>("leotheras the blind stop attacking");
        Register<LeotherasTheBlindSelectTargetForHoldAction>(
            "leotheras the blind select target for hold");
        Register<LeotherasTheBlindManageDpsHoldTimersAction>(
            "leotheras the blind manage dps hold timers");
        Register<LeotherasTheBlindSetPetStanceAction>("leotheras the blind set pet stance");
        Register<LeotherasTheBlindCommandPetTargetAction>("leotheras the blind command pet target");
        Register<LeotherasTheBlindAnnounceClassRolesAction>(
            "leotheras the blind announce class roles");

        // Fathom-Lord Karathress
        Register<FathomLordKarathressTanksPositionTargetsAction>(
            "fathom-lord karathress tanks position targets");
        Register<FathomLordKarathressPositionCaribdisTankHealerAction>(
            "fathom-lord karathress position caribdis tank healer");
        Register<FathomLordKarathressHealCaribdisTankAction>(
            "fathom-lord karathress heal caribdis tank");
        Register<FathomLordKarathressMisdirectToTanksAction>(
            "fathom-lord karathress misdirect to tanks");
        Register<FathomLordKarathressAssignDpsPriorityAction>(
            "fathom-lord karathress assign dps priority");
        RegisterNamed<SscSelectTargetForHoldAction>(
            "fathom-lord karathress select target for hold");
        Register<FathomLordKarathressManageDpsTimerAction>(
            "fathom-lord karathress manage dps timer");
        Register<FathomLordKarathressSetPetStanceAction>("fathom-lord karathress set pet stance");
        Register<FathomLordKarathressCommandPetTargetAction>(
            "fathom-lord karathress command pet target");
        RegisterNamed<SscSpreadRangedAction>(
            "fathom-lord karathress spread ranged", SscHelpers::CARIBDIS_RANGED_SPREAD_DISTANCE);
        Register<FathomLordKarathressDropToGroundAfterCycloneAction>(
            "fathom-lord karathress drop to ground after cyclone");

        // Morogrim Tidewalker
        Register<MorogrimTidewalkerPositionMainTankAction>(
            "morogrim tidewalker position main tank");
        Register<MorogrimTidewalkerStackRangedBehindBossAction>(
            "morogrim tidewalker stack ranged behind boss");
        Register<MorogrimTidewalkerReturnToBossAction>("morogrim tidewalker return to boss");
        RegisterNamed<SscMisdirectToMainTankAction>(
            "morogrim tidewalker misdirect to main tank",
            SscHelpers::SscBosses::DATA_MOROGRIM_TIDEWALKER);

        // Lady Vashj <Coilfang Matron>
        Register<LadyVashjMainTankPositionBossAction>("lady vashj main tank position boss");
        Register<LadyVashjPhase1SpreadRangedInArcAction>("lady vashj phase 1 spread ranged in arc");
        Register<LadyVashjAssignStationSlotsAction>("lady vashj assign station slots");
        Register<LadyVashjPhase2PositionAtStationAction>("lady vashj phase 2 position at station");
        Register<LadyVashjPhase3PositionRangedAction>("lady vashj phase 3 position ranged");
        Register<LadyVashjPhase3MoveIntoSightAction>("lady vashj phase 3 move into sight");
        Register<LadyVashjAssignGroundingShamanAction>("lady vashj assign grounding shaman");
        Register<LadyVashjSetGroundingTotemInMainTankGroupAction>(
            "lady vashj set grounding totem in main tank group");
        Register<LadyVashjStaticChargeMoveAwayFromGroupAction>(
            "lady vashj static charge move away from group");
        RegisterNamed<SscMisdirectToMainTankAction>(
            "lady vashj misdirect to main tank", SscHelpers::SscBosses::DATA_LADY_VASHJ);
        Register<LadyVashjAssignTargetPriorityAction>("lady vashj assign target priority");
        Register<LadyVashjTankApplyFearWardAction>("lady vashj tank apply fear ward");
        Register<LadyVashjPositionCoilfangStriderAction>("lady vashj position coilfang strider");
        Register<LadyVashjPositionCoilfangEliteAction>("lady vashj position coilfang elite");
        Register<LadyVashjTankWaitInTheMiddleAction>("lady vashj tank wait in the middle");
        Register<LadyVashjAssignTaintedCoreLooterAction>("lady vashj assign tainted core looter");
        Register<LadyVashjAttackTaintedElementalAction>("lady vashj attack tainted elemental");
        Register<LadyVashjLootTaintedCoreAction>("lady vashj loot tainted core");
        Register<LadyVashjPassTheTaintedCoreAction>("lady vashj pass the tainted core");
        Register<LadyVashjDestroyTaintedCoreAction>("lady vashj destroy tainted core");
        Register<LadyVashjSetPetStanceAction>("lady vashj set pet stance");
        Register<LadyVashjCommandPetTargetAction>("lady vashj command pet target");
        Register<LadyVashjReturnToTheGroundAction>("lady vashj return to the ground");
        Register<LadyVashjAvoidToxicSporesAction>("lady vashj avoid toxic spores");
        Register<LadyVashjMeleeMoveAroundToxicSporesAction>(
            "lady vashj melee move around toxic spores");
        Register<LadyVashjRangedReachAroundToxicSporesAction>(
            "lady vashj ranged reach around toxic spores");
        Register<LadyVashjPaladinUseHandOfFreedomAction>("lady vashj paladin use hand of freedom");
        Register<LadyVashjRogueUseCloakOfShadowsAction>("lady vashj rogue use cloak of shadows");
    }
};

#endif
