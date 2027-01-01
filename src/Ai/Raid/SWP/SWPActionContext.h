/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SWPACTIONCONTEXT_H
#define PLAYERBOTS_SWPACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "SWPActions.h"

class RaidSwpActionContext : public NamedObjectContext<Action>
{
public:
    RaidSwpActionContext()
    {
        // Shared
        Register<SunwellResetEncounterStatesAction>("sunwell reset encounter states");
        Register<SunwellAssignClassRolesAction>("sunwell assign class roles");
        Register<SunwellRemoveAuraAction>("sunwell remove aura");

        // Trash
        Register<VolatileFiendInterceptAction>("volatile fiend intercept");
        Register<VolatileFiendMoveAwayAction>("volatile fiend move away");
        Register<ApocalypseGuardAttackWithHolyMagicAction>(
            "apocalypse guard attack with holy magic");

        // Kalecgos
        Register<KalecgosAnnounceBossHealthAction>("kalecgos announce boss health");
        RegisterNamed<SunwellMisdirectToMainTankAction>(
            "kalecgos misdirect to main tank", SwpHelpers::SwpBosses::DATA_KALECGOS);
        Register<KalecgosSurfaceTankPositionDragonAction>("kalecgos surface tank position dragon");
        Register<KalecgosEnterSpectralRiftAction>("kalecgos enter spectral rift");
        Register<KalecgosSpreadRangedAction>("kalecgos spread ranged");
        RegisterNamed<SunwellRemoveDebuffWithImmunityAction>("kalecgos remove arcane buffet");
        Register<KalecgosSathrovarrTankStandWithKalecAction>(
            "kalecgos sathrovarr tank stand with kalec");
        Register<KalecgosUpdateRaidAssignmentsAction>("kalecgos update raid assignments");
        Register<KalecgosStopAttackingForHoldAction>("kalecgos stop attacking for hold");
        Register<KalecgosSelectTargetForHoldAction>("kalecgos select target for hold");
        Register<KalecgosAssistTankSelectBossAction>("kalecgos assist tank select boss");
        Register<KalecgosSetPetStanceAction>("kalecgos set pet stance");

        // Brutallus
        RegisterNamed<SunwellMisdirectToMainTankAction>(
            "brutallus misdirect to main tank", SwpHelpers::SwpBosses::DATA_BRUTALLUS);
        Register<BrutallusTanksPositionAndSwapAction>("brutallus tanks position and swap");
        Register<BrutallusPositionMeleeAtRearCenterAction>(
            "brutallus position melee at rear center");
        Register<BrutallusPositionRangedInTwoGroupsAction>(
            "brutallus position ranged in two groups");
        RegisterNamed<SunwellRemoveDebuffWithImmunityAction>("brutallus remove burn");
        Register<BrutallusIsolateBurnAction>("brutallus isolate burn");

        // Felmyst
        RegisterNamed<SunwellMisdirectToMainTankAction>(
            "felmyst misdirect to main tank", SwpHelpers::SwpBosses::DATA_FELMYST);
        Register<FelmystTanksPositionBossOnGroundAction>("felmyst tanks position boss on ground");
        Register<FelmystRangedStackInThreeGroupsAction>("felmyst ranged stack in three groups");
        Register<FelmystMeleeStackBehindBossAction>("felmyst melee stack behind boss");
        RegisterNamed<SunwellRemoveDebuffWithImmunityAction>("felmyst remove encapsulate");
        Register<FelmystRunAwayFromEncapsulatedPlayerAction>(
            "felmyst run away from encapsulated player");
        Register<FelmystMassDispelGasNovaAction>("felmyst mass dispel gas nova");
        Register<FelmystMoveIntoMassDispelReachAction>("felmyst move into mass dispel reach");
        Register<FelmystMoveToAirGroupPositionAction>("felmyst move to air group position");
        Register<FelmystAvoidDemonicVaporAction>("felmyst avoid demonic vapor");
        Register<FelmystKiteDemonicVaporAction>("felmyst kite demonic vapor");
        Register<FelmystCcUnyieldingDeadAction>("felmyst cc unyielding dead");
        Register<FelmystMoveToSafeFogLaneAction>("felmyst move to safe fog lane");
        Register<FelmystMeleeClearTargetAction>("felmyst melee clear target");
        Register<FelmystKillCharmedPlayerAction>("felmyst kill charmed player");
        Register<FelmystManageLandingDpsTimerAction>("felmyst manage landing dps timer");
        Register<FelmystStopAttackingForLandingAction>("felmyst stop attacking for landing");
        Register<FelmystSelectTargetForHoldAction>("felmyst select target for hold");
        Register<FelmystSetPetStanceAction>("felmyst set pet stance");

        // Eredar Twins
        Register<EredarTwinsAnnounceClassRolesAction>("eredar twins announce class roles");
        Register<EredarTwinsJumpFromBalconyAction>("eredar twins jump from balcony");
        Register<EredarTwinsMisdirectToTanksAction>("eredar twins misdirect to tanks");
        Register<EredarTwinsPositionSacrolashTanksAction>("eredar twins position sacrolash tanks");
        Register<EredarTwinsAlythessTankMoveOutOfBlazeAction>(
            "eredar twins alythess tank move out of blaze");
        Register<EredarTwinsRangedStackAtBalconyEdgeAction>(
            "eredar twins ranged stack at balcony edge");
        Register<EredarTwinsStackBehindAlythessAction>("eredar twins stack behind alythess");
        Register<EredarTwinsStepAsideFromStackAction>("eredar twins step aside from stack");
        RegisterNamed<SunwellRemoveDebuffWithImmunityAction>("eredar twins remove flame sear");
        Register<EredarTwinsStartDpsHoldTimerAction>("eredar twins start dps hold timer");
        Register<EredarTwinsDpsPrioritizeSacrolashAction>("eredar twins dps prioritize sacrolash");
        Register<EredarTwinsSetPetStanceAction>("eredar twins set pet stance");
        Register<EredarTwinsConflagrationTargetMoveFromGroupAction>(
            "eredar twins conflagration target move from group");
        Register<EredarTwinsDispelConflagrationTargetAction>(
            "eredar twins dispel conflagration target");

        // M'uru
        Register<MuruMisdirectEnemyToTankAction>("m'uru misdirect enemy to tank");
        Register<MuruMainTankPickUpEntropiusAction>("m'uru main tank pick up entropius");
        Register<MuruTankStopAttackingMuruAction>("m'uru tank stop attacking m'uru");
        Register<MuruTankSelectMuruAction>("m'uru tank select m'uru");
        Register<MuruPositionRangedByPhaseAction>("m'uru position ranged by phase");
        Register<MuruStartEntropiusDpsHoldTimerAction>("m'uru start entropius dps hold timer");
        Register<MuruAssignDpsPriorityAction>("m'uru assign dps priority");
        Register<MuruTanksMoveSentinelToSafePositionAction>(
            "m'uru tanks move sentinel to safe position");
        Register<MuruSecondAssistTankGuardRangedAction>("m'uru second assist tank guard ranged");
        Register<MuruKillDarkFiendsWithDispelAction>("m'uru kill dark fiends with dispel");
        Register<MuruMeleeFleeTheDarknessAction>("m'uru melee flee the darkness");
        Register<MuruCastStunOnBerserkerAction>("m'uru cast stun on berserker");
        Register<MuruDisarmBerserkerAction>("m'uru disarm berserker");
        Register<MuruInterruptFelFireballAction>("m'uru interrupt fel fireball");
        Register<MuruCastSpellstealOnSpellFuryAction>("m'uru cast spellsteal on spell fury");
        Register<MuruWarlockEnslaveVoidSpawnAction>("m'uru warlock enslave void spawn");
        Register<MuruVoidSpawnCastShadowBoltVolleyAction>(
            "m'uru void spawn cast shadow bolt volley");
        Register<MuruMoveClearOfVoidZonesAndFiendsAction>(
            "m'uru move clear of void zones and fiends");
        Register<MuruEscapeTheSingularityAction>("m'uru escape the singularity");
        Register<MuruSetPetStanceAction>("m'uru set pet stance");
        Register<MuruCommandPetTargetAction>("m'uru command pet target");

        // Kil'jaeden <The Deceiver>
        Register<KiljaedenAnnounceDragonOrbUserAction>("kil'jaeden announce dragon orb user");
        Register<KiljaedenControlHandsOfTheDeceiverAction>(
            "kil'jaeden control hands of the deceiver");
        Register<KiljaedenMarkHandOfTheDeceiverAction>("kil'jaeden mark hand of the deceiver");
        Register<KiljaedenMoveHolyPaladinIntoStunRangeAction>(
            "kil'jaeden move holy paladin into stun range");
        Register<KiljaedenTankAssignedHandAction>("kil'jaeden tank assigned hand");
        Register<KiljaedenMisdirectHandToTankAction>("kil'jaeden misdirect hand to tank");
        Register<KiljaedenStartDpsHoldTimerAction>("kil'jaeden start dps hold timer");
        Register<KiljaedenSelectTargetForHoldAction>("kil'jaeden select target for hold");
        Register<KiljaedenPickUpSinisterReflectionAction>("kil'jaeden pick up sinister reflection");
        Register<KiljaedenPositionAndMoveTanksAction>("kil'jaeden position and move tanks");
        Register<KiljaedenPositionMeleeAndAvoidArmageddonsAction>(
            "kil'jaeden position melee and avoid armageddons");
        Register<KiljaedenPositionRangedAndAvoidArmageddonsAction>(
            "kil'jaeden position ranged and avoid armageddons");
        RegisterNamed<SunwellRemoveDebuffWithImmunityAction>("kil'jaeden remove fire bloom");
        Register<KiljaedenStackForShieldOfTheBlueAction>("kil'jaeden stack for shield of the blue");
        Register<KiljaedenUseDragonOrbAction>("kil'jaeden use dragon orb");
        Register<KiljaedenDragonBuffAndProtectRaidAction>(
            "kil'jaeden dragon buff and protect raid");
        Register<KiljaedenReleaseStaleRootAction>("kil'jaeden release stale root");
    }
};

#endif
