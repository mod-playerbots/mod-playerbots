/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDACTIONCONTEXT_H
#define PLAYERBOTS_ULDACTIONCONTEXT_H

#include "Action.h"
#include "BossAuraActions.h"
#include "NamedObjectContext.h"
#include "UldActions.h"

class RaidUlduarActionContext : public NamedObjectContext<Action>
{
public:
    RaidUlduarActionContext()
    {
        Register<FlameLeviathanVehicleAction>("flame leviathan vehicle");
        Register<FlameLeviathanEnterVehicleAction>("flame leviathan enter vehicle");
        Register<RazorscaleAvoidDevouringFlameAction>("razorscale avoid devouring flames");
        Register<RazorscaleAvoidSentinelAction>("razorscale avoid sentinel");
        Register<RazorscaleIgnoreBossAction>("razorscale ignore flying alone");
        Register<RazorscaleAvoidWhirlwindAction>("razorscale avoid whirlwind");
        Register<RazorscaleGroundedAction>("razorscale grounded");
        Register<RazorscaleHarpoonAction>("razorscale harpoon action");
        Register<RazorscaleFuseArmorAction>("razorscale fuse armor action");
        Register<BossFireResistanceAction>("razorscale fire resistance action", "razorscale");
        Register<BossFireResistanceAction>(
            "ignis fire resistance action", "ignis the furnace master");
        Register<IronAssemblyLightningTendrilsAction>("iron assembly lightning tendrils action");
        Register<IronAssemblyOverloadAction>("iron assembly overload action");
        Register<IronAssemblyRuneOfPowerAction>("iron assembly rune of power action");
        Register<KologarnMarkDpsTargetAction>("kologarn mark dps target action");
        Register<KologarnFallFromFloorAction>("kologarn fall from floor action");
        Register<BossNatureResistanceAction>("kologarn nature resistance action", "kologarn");
        Register<KologarnRubbleSlowdownAction>("kologarn rubble slowdown action");
        Register<KologarnEyebeamAction>("kologarn eyebeam action");
        Register<KologarnRtiTargetAction>("kologarn rti target action");
        Register<KologarnCrunchArmorAction>("kologarn crunch armor action");
        Register<AuriayaFallFromFloorAction>("auriaya fall from floor action");
        Register<HodirMoveSnowpackedIcicleAction>("hodir move snowpacked icicle");
        Register<HodirBitingColdJumpAction>("hodir biting cold jump");
        Register<BossFrostResistanceAction>("hodir frost resistance action", "hodir");
        Register<FreyaMoveAwayNatureBombAction>("freya move away nature bomb");
        Register<BossFireResistanceAction>("freya fire resistance action", "freya");
        Register<BossNatureResistanceAction>("freya nature resistance action", "freya");
        Register<FreyaMarkDpsTargetAction>("freya mark dps target action");
        Register<FreyaMoveToHealingSporeAction>("freya move to healing spore action");
        Register<BossFrostResistanceAction>("thorim frost resistance action", "thorim");
        Register<BossNatureResistanceAction>("thorim nature resistance action", "thorim");
        Register<ThorimUnbalancingStrikeAction>("thorim unbalancing strike action");
        Register<ThorimMarkDpsTargetAction>("thorim mark dps target action");
        Register<ThorimArenaPositioningAction>("thorim arena positioning action");
        Register<ThorimGauntletPositioningAction>("thorim gauntlet positioning action");
        Register<ThorimFallFromFloorAction>("thorim fall from floor action");
        Register<ThorimPhase2PositioningAction>("thorim phase 2 positioning action");
        Register<BossFireResistanceAction>("mimiron fire resistance action", "mimiron");
        Register<MimironShockBlastAction>("mimiron shock blast action");
        Register<MimironPhase1PositioningAction>("mimiron phase 1 positioning action");
        Register<MimironP3Wx2LaserBarrageAction>("mimiron p3wx2 laser barrage action");
        Register<MimironRapidBurstAction>("mimiron rapid burst action");
        Register<MimironAerialCommandUnitAction>("mimiron aerial command unit action");
        Register<MimironRocketStrikeAction>("mimiron rocket strike action");
        Register<MimironPhase4MarkDpsAction>("mimiron phase 4 mark dps action");
        Register<MimironCheatAction>("mimiron cheat action");
        Register<VezaxCheatAction>("vezax cheat action");
        Register<VezaxShadowCrashAction>("vezax shadow crash action");
        Register<VezaxMarkOfTheFacelessAction>("vezax mark of the faceless action");
        Register<BossShadowResistanceAction>("vezax shadow resistance action", "general vezax");
        Register<BossShadowResistanceAction>("sara shadow resistance action", "sara");
        Register<BossShadowResistanceAction>("yogg-saron shadow resistance action", "yogg-saron");
        Register<YoggSaronOminousCloudCheatAction>("yogg-saron ominous cloud cheat action");
        Register<YoggSaronGuardianPositioningAction>("yogg-saron guardian positioning action");
        Register<YoggSaronSanityAction>("yogg-saron sanity action");
        Register<YoggSaronDeathOrbAction>("yogg-saron death orb action");
        Register<YoggSaronMaladyOfTheMindAction>("yogg-saron malady of the mind action");
        Register<YoggSaronMarkTargetAction>("yogg-saron mark target action");
        Register<YoggSaronBrainLinkAction>("yogg-saron brain link action");
        Register<YoggSaronMoveToEnterPortalAction>("yogg-saron move to enter portal action");
        Register<YoggSaronUsePortalAction>("yogg-saron use portal action");
        Register<YoggSaronFallFromFloorAction>("yogg-saron fall from floor action");
        Register<YoggSaronBossRoomMovementCheatAction>(
            "yogg-saron boss room movement cheat action");
        Register<YoggSaronIllusionRoomAction>("yogg-saron illusion room action");
        Register<YoggSaronMoveToExitPortalAction>("yogg-saron move to exit portal action");
        Register<YoggSaronLunaticGazeAction>("yogg-saron lunatic gaze action");
        Register<YoggSaronPhase3PositioningAction>("yogg-saron phase 3 positioning action");
    }
};

#endif
