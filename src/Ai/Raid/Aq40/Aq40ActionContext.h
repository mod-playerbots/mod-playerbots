/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AQ40ACTIONCONTEXT_H
#define PLAYERBOTS_AQ40ACTIONCONTEXT_H

#include "Aq40Actions.h"
#include "NamedObjectContext.h"

class RaidAq40ActionContext : public NamedObjectContext<Action>
{
public:
    RaidAq40ActionContext()
    {
        // General
        Register<Aq40ResetEncounterStatesAction>("aq40 reset encounter states");
        Register<Aq40TrackEncounterAction>("aq40 track encounter");
        Register<Aq40AssignAddTanksAction>("aq40 assign add tanks");
        Register<Aq40DropToGroundAction>("aq40 drop to ground");
        Register<Aq40TankTauntAssignedTargetAction>("aq40 tank taunt assigned target");
        RegisterNamed<Aq40StopAttackingAction>("aq40 stop attacking without assigned target");
        Register<Aq40RangedMoveIntoBossRangeAction>("aq40 ranged move into boss range");

        // The Prophet Skeram
        Register<TheProphetSkeramAssignPlatformsAction>("the prophet skeram assign platforms");
        Register<TheProphetSkeramCrowdControlMindControlledAction>(
            "the prophet skeram crowd control mind controlled");
        Register<TheProphetSkeramMoveToAssignedPlatformAction>(
            "the prophet skeram move to assigned platform");
        RegisterNamed<Aq40AttackAssignedTargetAction>("the prophet skeram assign dps priority");

        // Bug Trio
        Register<BugTrioMoveAwayFromPoisonCloudAction>("bug trio move away from poison cloud");
        Register<BugTrioTanksSeparateBossesAction>("bug trio tanks separate bosses");
        RegisterNamed<Aq40AttackAssignedTargetAction>("bug trio assign dps priority");

        // Battleguard Sartura
        Register<BattleguardSarturaMoveAwayFromWhirlwindAction>(
            "battleguard sartura move away from whirlwind");
        RegisterNamed<Aq40AttackAssignedTargetAction>("battleguard sartura assign dps priority");
        Register<BattleguardSarturaMarkKillTargetAction>("battleguard sartura mark kill target");

        // Fankriss the Unyielding
        Register<FankrissTheUnyieldingSwapTanksAction>("fankriss the unyielding swap tanks");
        Register<FankrissTheUnyieldingMarkKillTargetAction>(
            "fankriss the unyielding mark kill target");
        Register<FankrissTheUnyieldingMainTankAttackBossAction>(
            "fankriss the unyielding main tank attack boss");
        Register<FankrissTheUnyieldingTanksPickUpSpawnsAction>(
            "fankriss the unyielding tanks pick up spawns");

        // Viscidus
        Register<ViscidusEscapeToxinCloudsAction>("viscidus escape toxin clouds");
        Register<ViscidusCastFrostSpellsAction>("viscidus cast frost spells");
        Register<ViscidusMeleeShatterAction>("viscidus melee shatter");
        Register<ViscidusTankDragClearOfToxinAction>("viscidus tank drag clear of toxin");
        Register<ViscidusMeleeMoveAroundToxinAction>("viscidus melee move around toxin");
        Register<ViscidusPositionRangedOnRingAction>("viscidus position ranged on ring");
        RegisterNamed<Aq40AttackAssignedTargetAction>("viscidus assign dps priority");
        Register<ViscidusApplyFrostOilAction>("viscidus apply frost oil");
        Register<ViscidusDropCleansingTotemAction>("viscidus drop cleansing totem");

        // Princess Huhuran
        Register<PrincessHuhuranAssignPoisonBoltSoakersAction>(
            "princess huhuran assign poison bolt soakers");
        Register<PrincessHuhuranSwapTanksAction>("princess huhuran swap tanks");
        Register<PrincessHuhuranSoakersStandNearBossAction>(
            "princess huhuran soakers stand near boss");
        Register<PrincessHuhuranSpreadRangedAndHealersAction>(
            "princess huhuran spread ranged and healers");
        Register<PrincessHuhuranTranquilizingShotAction>("princess huhuran tranquilizing shot");
        Register<PrincessHuhuranCureWyvernStingAction>("princess huhuran cure wyvern sting");
        RegisterNamed<Aq40AttackAssignedTargetAction>("princess huhuran assign dps priority");

        // Twin Emperors
        Register<TwinEmperorsWarlockMoveToStartSpotAction>(
            "twin emperors warlock move to start spot");
        Register<TwinEmperorsAssignTanksAndSidesAction>("twin emperors assign tanks and sides");
        Register<TwinEmperorsMoveAwayFromExplodingBugAction>(
            "twin emperors move away from exploding bug");
        Register<TwinEmperorsEscapeBlizzardAction>("twin emperors escape blizzard");
        Register<TwinEmperorsMoveAwayFromVeklorAction>("twin emperors move away from vek'lor");
        Register<TwinEmperorsClearVeknilashLandingSpotAction>(
            "twin emperors clear vek'nilash landing spot");
        Register<TwinEmperorsLeadEmperorToPlatformAction>("twin emperors lead emperor to platform");
        Register<TwinEmperorsDropEmperorThreatAction>("twin emperors drop emperor threat");
        Register<EmperorVeknilashTankUseDefensiveCooldownAction>(
            "emperor vek'nilash tank use defensive cooldown");
        Register<EmperorVeklorWarlockVoidwalkerSacrificeAction>(
            "emperor vek'lor warlock voidwalker sacrifice");
        Register<EmperorVeklorWaitingTankTauntBossAction>(
            "emperor vek'lor waiting tank taunt boss");
        Register<TwinEmperorsTanksPositionEmperorsAction>("twin emperors tanks position emperors");
        Register<EmperorVeklorWarlockTankKeepRangeAction>(
            "emperor vek'lor warlock tank keep range");
        Register<TwinEmperorsMeleeLeaveLandingSpotsAction>(
            "twin emperors melee leave landing spots");
        Register<TwinEmperorsDpsMoveToAssignedEmperorAction>(
            "twin emperors dps move to assigned emperor");
        Register<TwinEmperorsHealersPositionBetweenTankAndWarlockAction>(
            "twin emperors healers position between tank and warlock");
        Register<TwinEmperorsHealEmperorTargetsAction>("twin emperors heal emperor targets");
        Register<TwinEmperorsWarlockSetPetPassiveAction>("twin emperors warlock set pet passive");
        Register<TwinEmperorsWarlockPrepareForVeklorAction>(
            "twin emperors warlock prepare for vek'lor");
        Register<EmperorVeklorWarlockTankCastSearingPainAction>(
            "emperor vek'lor warlock tank cast searing pain");
        Register<EmperorVeklorTankDemoralizingShoutAction>(
            "emperor vek'lor tank demoralizing shout");
        RegisterNamed<Aq40AttackAssignedTargetAction>("twin emperors assign dps priority");

        // Ouro
        Register<OuroMoveOutOfFrontalConeAction>("ouro move out of frontal cone");
        Register<OuroAvoidDirtMoundAction>("ouro avoid dirt mound");
        Register<OuroAcceptNewMainTankAction>("ouro accept new main tank");
        RegisterNamed<Aq40AttackAssignedTargetAction>("ouro assign dps priority");

        // C'Thun
        Register<CthunPullerMoveToPullSpotAction>("c'thun puller move to pull spot");
        Register<CthunTrailPullerAction>("c'thun trail puller");
        Register<EyeOfCthunTrackDarkGlareAction>("eye of c'thun track dark glare");
        Register<CthunAssignSpotsAction>("c'thun assign spots");
        Register<CthunAssignTentacleKillersAction>("c'thun assign tentacle killers");
        Register<CthunAssignGiantClawTanksAction>("c'thun assign giant claw tanks");
        Register<CthunSendSpitOutTriggerAction>("c'thun send spit-out trigger");
        Register<CthunExitStomachAction>("c'thun exit stomach");
        Register<EyeOfCthunDodgeDarkGlareAction>("eye of c'thun dodge dark glare");
        Register<EyeOfCthunPullerHoldPullSpotAction>("eye of c'thun puller hold pull spot");
        Register<EyeOfCthunMoveToAssignedSpotAction>("eye of c'thun move to assigned spot");
        Register<CthunMoveToStackAction>("c'thun move to stack");
        Register<CthunMeleeMoveIntoBurnRangeAction>("c'thun melee move into burn range");
        RegisterNamed<Aq40StopAttackingAction>("c'thun melee hold until in burn range");
        Register<CthunHealersDamageCthunAction>("c'thun healers damage c'thun");
        Register<CthunHealersDamageFleshTentaclesAction>("c'thun healers damage flesh tentacles");
        RegisterNamed<Aq40AttackAssignedTargetAction>("c'thun assign dps priority");
    }
};

#endif
