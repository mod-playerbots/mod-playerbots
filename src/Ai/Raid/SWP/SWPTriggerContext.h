/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SWPTRIGGERCONTEXT_H
#define PLAYERBOTS_SWPTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "SWPTriggers.h"

class RaidSwpTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidSwpTriggerContext()
    {
        // Shared
        Register<SunwellNoEncounterInProgressTrigger>("sunwell no encounter in progress");
        Register<SunwellClassRolesShouldBeAssignedTrigger>(
            "sunwell class roles should be assigned");
        Register<SunwellAuraToRemoveTrigger>("sunwell aura to remove");

        // Trash
        Register<VolatileFiendSelfDestructsWhenNearTrigger>(
            "volatile fiend self destructs when near");
        Register<ApocalypseGuardProtectedByInfernalDefenseTrigger>(
            "apocalypse guard protected by infernal defense");

        // Kalecgos
        Register<KalecgosShouldCommunicateBossHealthTrigger>(
            "kalecgos should communicate boss health");
        RegisterNamed<SunwellHunterShouldMisdirectTrigger>(
            "kalecgos hunter should misdirect", SwpHelpers::SwpBosses::DATA_KALECGOS);
        Register<KalecgosRequiresTankRotationTrigger>("kalecgos requires tank rotation");
        Register<KalecgosSpectralRiftIsOpenTrigger>("kalecgos spectral rift is open");
        Register<KalecgosRangedShouldSpreadOnSurfaceTrigger>(
            "kalecgos ranged should spread on surface");
        Register<KalecgosTooManyArcaneBuffetStacksTrigger>(
            "kalecgos too many arcane buffet stacks");
        Register<KalecgosTankInSpectralRealmTrigger>("kalecgos tank in spectral realm");
        Register<KalecgosShouldManageRaidAssignmentsTrigger>(
            "kalecgos should manage raid assignments");
        Register<KalecgosDpsHoldIsActiveTrigger>("kalecgos dps hold is active");
        Register<KalecgosAssistTankPullHoldIsActiveTrigger>(
            "kalecgos assist tank pull hold is active");
        Register<KalecgosShouldManagePetAggressionTrigger>("kalecgos should manage pet aggression");

        // Brutallus
        RegisterNamed<SunwellHunterShouldMisdirectTrigger>(
            "brutallus hunter should misdirect", SwpHelpers::SwpBosses::DATA_BRUTALLUS);
        Register<BrutallusShouldBeTankedByTwoTrigger>("brutallus should be tanked by two");
        Register<BrutallusMeleeShouldStandInPlaceTrigger>("brutallus melee should stand in place");
        Register<BrutallusRangedShouldSoakMeteorSlashTrigger>(
            "brutallus ranged should soak meteor slash");
        Register<BrutallusBurnOnNonTankTrigger>("brutallus burn on non-tank");
        Register<BrutallusIsEnragedTrigger>("brutallus is enraged");

        // Felmyst
        Register<FelmystHunterShouldMisdirectTrigger>("felmyst hunter should misdirect");
        Register<FelmystGroundPhaseShouldBeTankedTrigger>("felmyst ground phase should be tanked");
        Register<FelmystRangedShouldPositionToDispelAndFleeTrigger>(
            "felmyst ranged should position to dispel and flee");
        Register<FelmystMeleeShouldStayTogetherTrigger>("felmyst melee should stay together");
        Register<FelmystEncapsulateOnMageOrPaladinTrigger>(
            "felmyst encapsulate on mage or paladin");
        Register<FelmystEncapsulateTargetingRogueTrigger>("felmyst encapsulate targeting rogue");
        Register<FelmystNearEncapsulatedPlayerTrigger>("felmyst near encapsulated player");
        Register<FelmystPlayerHasGasNovaTrigger>("felmyst player has gas nova");
        Register<FelmystTakeoffIsNearTrigger>("felmyst takeoff is near");
        Register<FelmystAirPhaseHasStartedTrigger>("felmyst air phase has started");
        Register<FelmystShouldAvoidDemonicVaporTrailsTrigger>(
            "felmyst should avoid demonic vapor trails");
        Register<FelmystTargetedByDemonicVaporTrigger>("felmyst targeted by demonic vapor");
        Register<FelmystFogOfCorruptionIsActiveTrigger>("felmyst fog of corruption is active");
        Register<FelmystMeleeCannotReachFlyingBossTrigger>(
            "felmyst melee cannot reach flying boss");
        Register<FelmystPlayerIsCharmedByFogTrigger>("felmyst player is charmed by fog");
        Register<FelmystShouldHoldDpsWhileLandingTrigger>("felmyst should hold dps while landing");
        Register<FelmystLandingDpsHoldIsActiveTrigger>("felmyst landing dps hold is active");
        Register<FelmystShouldManagePetAggressionTrigger>("felmyst should manage pet aggression");

        // Eredar Twins
        Register<EredarTwinsShouldLeaveBalconyTrigger>("eredar twins should leave balcony");
        Register<EredarTwinsHunterShouldMisdirectTrigger>("eredar twins hunter should misdirect");
        Register<EredarTwinsSacrolashShouldBeTankedTrigger>(
            "eredar twins sacrolash should be tanked");
        Register<EredarTwinsAlythessShouldBeTankedTrigger>(
            "eredar twins alythess should be tanked");
        Register<EredarTwinsRangedShouldStackOnBalconyTrigger>(
            "eredar twins ranged should stack on balcony");
        Register<EredarTwinsOnlyAlythessRemainsTrigger>("eredar twins only alythess remains");
        Register<EredarTwinsAlythessTargetsNonTankTrigger>(
            "eredar twins alythess targets non-tank");
        Register<EredarTwinsTooManyFlameTouchedStacksTrigger>(
            "eredar twins too many flame touched stacks");
        Register<EredarTwinsShouldHoldDpsAtStartTrigger>("eredar twins should hold dps at start");
        Register<EredarTwinsShouldFocusAttacksTrigger>("eredar twins should focus attacks");
        Register<EredarTwinsShouldManagePetAggressionTrigger>(
            "eredar twins should manage pet aggression");
        Register<EredarTwinsConflagrationTargetingRogueTrigger>(
            "eredar twins conflagration targeting rogue");
        Register<EredarTwinsActiveConflagrationTargetTrigger>(
            "eredar twins active conflagration target");
        Register<EredarTwinsConflagrationTargetIsStunnedTrigger>(
            "eredar twins conflagration target is stunned");

        // M'uru
        Register<MuruHunterShouldMisdirectTrigger>("m'uru hunter should misdirect");
        Register<MuruEntropiusShouldBeTankedTrigger>("m'uru entropius should be tanked");
        Register<MuruTankIsAttackingHeldMuruTrigger>("m'uru tank is attacking held m'uru");
        Register<MuruTankHasNothingToTankWhileMuruIsHeldTrigger>(
            "m'uru tank has nothing to tank while m'uru is held");
        Register<MuruRangedShouldStackOrSpreadTrigger>("m'uru ranged should stack or spread");
        Register<MuruShouldHoldDpsOnEntropiusTrigger>("m'uru should hold dps on entropius");
        Register<MuruShouldAssignDpsPriorityTrigger>("m'uru should assign dps priority");
        Register<MuruVoidSentinelShouldBeTankedTrigger>("m'uru void sentinel should be tanked");
        Register<MuruEntranceShouldBeGuardedTrigger>("m'uru entrance should be guarded");
        Register<MuruDarkFiendsSpawnedTrigger>("m'uru dark fiends spawned");
        Register<MuruDarknessIsActiveTrigger>("m'uru darkness is active");
        Register<MuruBerserkerHasFlurryTrigger>("m'uru berserker has flurry");
        Register<MuruBerserkerCanBeDisarmedTrigger>("m'uru berserker can be disarmed");
        Register<MuruFuryMageCastingFelFireballTrigger>("m'uru fury mage casting fel fireball");
        Register<MuruFuryMageHasSpellFuryTrigger>("m'uru fury mage has spell fury");
        Register<MuruVoidSpawnAvailableForEnslaveTrigger>("m'uru void spawn available for enslave");
        Register<MuruWarlockHasEnslavedVoidSpawnTrigger>("m'uru warlock has enslaved void spawn");
        Register<MuruVoidZoneIsNearTrigger>("m'uru void zone is near");
        Register<MuruDarkFiendIsNearTrigger>("m'uru dark fiend is near");
        Register<MuruTheSingularityIsNearTrigger>("m'uru the singularity is near");
        Register<MuruShouldManagePetAggressionTrigger>("m'uru should manage pet aggression");
        Register<MuruPetShouldSwitchTargetTrigger>("m'uru pet should switch target");

        // Kil'jaeden <The Deceiver>
        Register<KiljaedenHandsOfTheDeceiverAreActiveTrigger>(
            "kil'jaeden hands of the deceiver are active");
        Register<KiljaedenHandsShouldBeTankedSeparatelyTrigger>(
            "kil'jaeden hands should be tanked separately");
        Register<KiljaedenHunterShouldMisdirectTrigger>("kil'jaeden hunter should misdirect");
        Register<KiljaedenShouldHoldDpsAtStartTrigger>("kil'jaeden should hold dps at start");
        Register<KiljaedenDpsHoldIsActiveTrigger>("kil'jaeden dps hold is active");
        Register<KiljaedenShouldBeTankedTrigger>("kil'jaeden should be tanked");
        Register<KiljaedenMeleeShouldSplitIntoTwoGroupsTrigger>(
            "kil'jaeden melee should split into two groups");
        Register<KiljaedenRangedShouldKeepFormationTrigger>(
            "kil'jaeden ranged should keep formation");
        Register<KiljaedenFireBloomOnImmunityClassTrigger>(
            "kil'jaeden fire bloom on immunity class");
        Register<KiljaedenCastingDarknessOfAThousandSoulsTrigger>(
            "kil'jaeden casting darkness of a thousand souls");
        Register<KiljaedenDragonOrbIsActiveTrigger>("kil'jaeden dragon orb is active");
        Register<KiljaedenBotControlsDragonTrigger>("kil'jaeden bot controls dragon");
        Register<KiljaedenStaleRootAfterDragonTrigger>("kil'jaeden stale root after dragon");
    }
};

#endif
