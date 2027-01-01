/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TKTRIGGERCONTEXT_H
#define PLAYERBOTS_TKTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "TKTriggers.h"

class RaidTempestKeepTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidTempestKeepTriggerContext()
    {
        // Shared
        Register<TempestKeepNoEncounterInProgressTrigger>("tempest keep no encounter in progress");
        Register<TempestKeepStuckFallingTrigger>("tempest keep stuck falling");
        Register<TempestKeepClassRolesShouldBeAssignedTrigger>(
            "tempest keep class roles should be assigned");
        Register<TempestKeepShamanShouldProtectAgainstFearTrigger>(
            "tempest keep shaman should protect against fear");

        // Trash
        Register<CrimsonHandCenturionCastingArcaneFlurryTrigger>(
            "crimson hand centurion casting arcane flurry");
        Register<BloodwarderMarshalCastingWhirlwindTrigger>(
            "bloodwarder marshal casting whirlwind");

        // Al'ar <Phoenix God>
        Register<AlarHunterShouldMisdirectTrigger>("al'ar hunter should misdirect");
        Register<AlarFliesBetweenPlatformsTrigger>("al'ar flies between platforms");
        Register<AlarEmbersShouldBeTankedTrigger>("al'ar embers should be tanked");
        Register<AlarShouldAssignNonTankTargetTrigger>("al'ar should assign non-tank target");
        Register<AlarIncomingFlameQuillsTrigger>("al'ar incoming flame quills");
        Register<AlarRisingFromTheAshesTrigger>("al'ar rising from the ashes");
        Register<AlarInPhase2Trigger>("al'ar in phase 2");
        Register<AlarShouldManagePhaseTrackerTrigger>("al'ar should manage phase tracker");

        // Void Reaver
        Register<VoidReaverShouldBeTankedTrigger>("void reaver should be tanked");
        Register<VoidReaverKnockAwayPullsAggroToNonTanksTrigger>(
            "void reaver knock away pulls aggro to non-tanks");
        Register<VoidReaverRangedShouldStandBackTrigger>("void reaver ranged should stand back");
        Register<VoidReaverArcaneOrbIsIncomingTrigger>("void reaver arcane orb is incoming");

        // High Astromancer Solarian
        Register<HighAstromancerSolarianShouldBeTankedTrigger>(
            "high astromancer solarian should be tanked");
        Register<HighAstromancerSolarianBotHasWrathOfTheAstromancerTrigger>(
            "high astromancer solarian bot has wrath of the astromancer");
        Register<HighAstromancerSolarianSolariumPriestsSpawnedTrigger>(
            "high astromancer solarian solarium priests spawned");

        // Kael'thas Sunstrider <Lord of the Blood Elves>
        Register<KaelthasSunstriderShouldWaitForThaladredToApproachTrigger>(
            "kael'thas sunstrider should wait for thaladred to approach");
        Register<KaelthasSunstriderShouldWaitForNextEnemyTrigger>(
            "kael'thas sunstrider should wait for next enemy");
        Register<KaelthasSunstriderBearTankShouldShiftTrigger>(
            "kael'thas sunstrider bear tank should shift");
        Register<KaelthasSunstriderShouldWaitForThaladredToReviveTrigger>(
            "kael'thas sunstrider should wait for thaladred to revive");
        Register<KaelthasSunstriderChasedByThaladredTrigger>(
            "kael'thas sunstrider chased by thaladred");
        Register<KaelthasSunstriderThaladredIsClosingInTrigger>(
            "kael'thas sunstrider thaladred is closing in");
        Register<KaelthasSunstriderRangedShouldStandClearOfThaladredTrigger>(
            "kael'thas sunstrider ranged should stand clear of thaladred");
        Register<KaelthasSunstriderSanguinarOrTelonicusShouldBeTankedTrigger>(
            "kael'thas sunstrider sanguinar or telonicus should be tanked");
        Register<KaelthasSunstriderCapernianShouldBeTankedByWarlockTrigger>(
            "kael'thas sunstrider capernian should be tanked by warlock");
        Register<KaelthasSunstriderShouldStandBackFromCapernianTrigger>(
            "kael'thas sunstrider should stand back from capernian");
        Register<KaelthasSunstriderShouldHoldPhase3PositionsTrigger>(
            "kael'thas sunstrider should hold phase 3 positions");
        Register<KaelthasSunstriderAssignedTankShouldBeHealedTrigger>(
            "kael'thas sunstrider assigned tank should be healed");
        Register<KaelthasSunstriderShouldAssignAdvisorDpsPriorityTrigger>(
            "kael'thas sunstrider should assign advisor dps priority");
        Register<KaelthasSunstriderShouldManageAdvisorDpsTimerTrigger>(
            "kael'thas sunstrider should manage advisor dps timer");
        Register<KaelthasSunstriderLegendaryWeaponsAreAliveTrigger>(
            "kael'thas sunstrider legendary weapons are alive");
        Register<KaelthasSunstriderDevastationShouldBeTankedTrigger>(
            "kael'thas sunstrider devastation should be tanked");
        Register<KaelthasSunstriderLegendaryWeaponsShouldBeLootedTrigger>(
            "kael'thas sunstrider legendary weapons should be looted");
        Register<KaelthasSunstriderLegendaryWeaponShouldBeEquippedTrigger>(
            "kael'thas sunstrider legendary weapon should be equipped");
        Register<KaelthasSunstriderLegendaryWeaponShouldBeUsedTrigger>(
            "kael'thas sunstrider legendary weapon should be used");
        Register<KaelthasSunstriderHunterShouldMakeNetherSpikesTrigger>(
            "kael'thas sunstrider hunter should make nether spikes");
        Register<KaelthasSunstriderLegendaryWeaponsWereLostTrigger>(
            "kael'thas sunstrider legendary weapons were lost");
        Register<KaelthasSunstriderShouldRecordPullTrigger>(
            "kael'thas sunstrider should record pull");
        Register<KaelthasSunstriderAssistTankPullHoldIsActiveTrigger>(
            "kael'thas sunstrider assist tank pull hold is active");
        Register<KaelthasSunstriderFlameStrikeIsNearTrigger>(
            "kael'thas sunstrider flame strike is near");
        Register<KaelthasSunstriderHasEnteredTheFightTrigger>(
            "kael'thas sunstrider has entered the fight");
        Register<KaelthasSunstriderRaidMemberIsMindControlledTrigger>(
            "kael'thas sunstrider raid member is mind controlled");
        Register<KaelthasSunstriderInGravityLapsePhaseTrigger>(
            "kael'thas sunstrider in gravity lapse phase");
        Register<KaelthasSunstriderShouldManagePetAggressionTrigger>(
            "kael'thas sunstrider should manage pet aggression");
    }
};

#endif
