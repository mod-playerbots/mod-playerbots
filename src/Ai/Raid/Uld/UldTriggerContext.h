/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTRIGGERCONTEXT_H
#define PLAYERBOTS_ULDTRIGGERCONTEXT_H

#include "BossAuraTriggers.h"
#include "NamedObjectContext.h"
#include "UldTriggers.h"

class RaidUlduarTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidUlduarTriggerContext()
    {
        Register<FlameLeviathanOnVehicleTrigger>("flame leviathan on vehicle");
        Register<FlameLeviathanVehicleNearTrigger>("flame leviathan vehicle near");
        Register<RazorscaleFlyingAloneTrigger>("razorscale flying alone");
        Register<RazorscaleDevouringFlamesTrigger>("razorscale avoid devouring flames");
        Register<RazorscaleAvoidSentinelTrigger>("razorscale avoid sentinel");
        Register<RazorscaleAvoidWhirlwindTrigger>("razorscale avoid whirlwind");
        Register<RazorscaleGroundedTrigger>("razorscale grounded");
        Register<RazorscaleHarpoonAvailableTrigger>("razorscale harpoon trigger");
        Register<RazorscaleFuseArmorTrigger>("razorscale fuse armor trigger");
        Register<BossFireResistanceTrigger>("razorscale fire resistance trigger", "razorscale");
        Register<BossFireResistanceTrigger>(
            "ignis fire resistance trigger", "ignis the furnace master");
        Register<IronAssemblyLightningTendrilsTrigger>("iron assembly lightning tendrils trigger");
        Register<IronAssemblyOverloadTrigger>("iron assembly overload trigger");
        Register<IronAssemblyRuneOfPowerTrigger>("iron assembly rune of power trigger");
        Register<KologarnMarkDpsTargetTrigger>("kologarn mark dps target trigger");
        Register<KologarnFallFromFloorTrigger>("kologarn fall from floor trigger");
        Register<BossNatureResistanceTrigger>("kologarn nature resistance trigger", "kologarn");
        Register<KologarnRubbleSlowdownTrigger>("kologarn rubble slowdown trigger");
        Register<KologarnEyebeamTrigger>("kologarn eyebeam trigger");
        Register<KologarnRtiTargetTrigger>("kologarn rti target trigger");
        Register<KologarnCrunchArmorTrigger>("kologarn crunch armor trigger");
        Register<KologarnAttackDpsTargetTrigger>("kologarn attack dps target trigger");
        Register<AuriayaFallFromFloorTrigger>("auriaya fall from floor trigger");
        Register<HodirBitingColdTrigger>("hodir biting cold");
        Register<HodirNearSnowpackedIcicleTrigger>("hodir near snowpacked icicle");
        Register<BossFrostResistanceTrigger>("hodir frost resistance trigger", "hodir");
        Register<FreyaNearNatureBombTrigger>("freya near nature bomb");
        Register<BossFireResistanceTrigger>("freya fire resistance trigger", "freya");
        Register<BossNatureResistanceTrigger>("freya nature resistance trigger", "freya");
        Register<FreyaMarkDpsTargetTrigger>("freya mark dps target trigger");
        Register<FreyaMoveToHealingSporeTrigger>("freya move to healing spore trigger");
        Register<BossFrostResistanceTrigger>("thorim frost resistance trigger", "thorim");
        Register<BossNatureResistanceTrigger>("thorim nature resistance trigger", "thorim");
        Register<ThorimUnbalancingStrikeTrigger>("thorim unbalancing strike trigger");
        Register<ThorimMarkDpsTargetTrigger>("thorim mark dps target trigger");
        Register<ThorimArenaPositioningTrigger>("thorim arena positioning trigger");
        Register<ThorimGauntletPositioningTrigger>("thorim gauntlet positioning trigger");
        Register<ThorimFallFromFloorTrigger>("thorim fall from floor trigger");
        Register<ThorimPhase2PositioningTrigger>("thorim phase 2 positioning trigger");
        Register<BossFireResistanceTrigger>("mimiron fire resistance trigger", "mimiron");
        Register<MimironShockBlastTrigger>("mimiron shock blast trigger");
        Register<MimironPhase1PositioningTrigger>("mimiron phase 1 positioning trigger");
        Register<MimironP3Wx2LaserBarrageTrigger>("mimiron p3wx2 laser barrage trigger");
        Register<MimironRapidBurstTrigger>("mimiron rapid burst trigger");
        Register<MimironAerialCommandUnitTrigger>("mimiron aerial command unit trigger");
        Register<MimironRocketStrikeTrigger>("mimiron rocket strike trigger");
        Register<MimironPhase4MarkDpsTrigger>("mimiron phase 4 mark dps trigger");
        Register<MimironCheatTrigger>("mimiron cheat trigger");
        Register<VezaxCheatTrigger>("vezax cheat trigger");
        Register<VezaxShadowCrashTrigger>("vezax shadow crash trigger");
        Register<VezaxMarkOfTheFacelessTrigger>("vezax mark of the faceless trigger");
        Register<BossShadowResistanceTrigger>("vezax shadow resistance trigger", "general vezax");
        Register<BossShadowResistanceTrigger>("sara shadow resistance trigger", "sara");
        Register<BossShadowResistanceTrigger>("yogg-saron shadow resistance trigger", "yogg-saron");
        Register<YoggSaronOminousCloudCheatTrigger>("yogg-saron ominous cloud cheat trigger");
        Register<YoggSaronGuardianPositioningTrigger>("yogg-saron guardian positioning trigger");
        Register<YoggSaronSanityTrigger>("yogg-saron sanity trigger");
        Register<YoggSaronDeathOrbTrigger>("yogg-saron death orb trigger");
        Register<YoggSaronMaladyOfTheMindTrigger>("yogg-saron malady of the mind trigger");
        Register<YoggSaronMarkTargetTrigger>("yogg-saron mark target trigger");
        Register<YoggSaronBrainLinkTrigger>("yogg-saron brain link trigger");
        Register<YoggSaronMoveToEnterPortalTrigger>("yogg-saron move to enter portal trigger");
        Register<YoggSaronUsePortalTrigger>("yogg-saron use portal trigger");
        Register<YoggSaronFallFromFloorTrigger>("yogg-saron fall from floor trigger");
        Register<YoggSaronBossRoomMovementCheatTrigger>(
            "yogg-saron boss room movement cheat trigger");
        Register<YoggSaronIllusionRoomTrigger>("yogg-saron illusion room trigger");
        Register<YoggSaronMoveToExitPortalTrigger>("yogg-saron move to exit portal trigger");
        Register<YoggSaronLunaticGazeTrigger>("yogg-saron lunatic gaze trigger");
        Register<YoggSaronPhase3PositioningTrigger>("yogg-saron phase 3 positioning trigger");
    }
};

#endif
