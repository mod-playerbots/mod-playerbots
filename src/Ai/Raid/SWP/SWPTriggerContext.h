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
        creators["sunwell no encounter in progress"] =
            &RaidSwpTriggerContext::sunwell_no_encounter_in_progress;

        creators["sunwell class roles should be assigned"] =
            &RaidSwpTriggerContext::sunwell_class_roles_should_be_assigned;

        creators["sunwell aura to remove"] = &RaidSwpTriggerContext::sunwell_aura_to_remove;

        // Trash
        creators["volatile fiend self destructs when near"] =
            &RaidSwpTriggerContext::volatile_fiend_self_destructs_when_near;

        creators["apocalypse guard protected by infernal defense"] =
            &RaidSwpTriggerContext::apocalypse_guard_protected_by_infernal_defense;

        // Kalecgos
        creators["kalecgos should communicate boss health"] =
            &RaidSwpTriggerContext::kalecgos_should_communicate_boss_health;

        creators["kalecgos hunter should misdirect"] =
            &RaidSwpTriggerContext::kalecgos_hunter_should_misdirect;

        creators["kalecgos requires tank rotation"] =
            &RaidSwpTriggerContext::kalecgos_requires_tank_rotation;

        creators["kalecgos spectral rift is open"] =
            &RaidSwpTriggerContext::kalecgos_spectral_rift_is_open;

        creators["kalecgos ranged should spread on surface"] =
            &RaidSwpTriggerContext::kalecgos_ranged_should_spread_on_surface;

        creators["kalecgos too many arcane buffet stacks"] =
            &RaidSwpTriggerContext::kalecgos_too_many_arcane_buffet_stacks;

        creators["kalecgos tank in spectral realm"] =
            &RaidSwpTriggerContext::kalecgos_tank_in_spectral_realm;

        creators["kalecgos should manage raid assignments"] =
            &RaidSwpTriggerContext::kalecgos_should_manage_raid_assignments;

        creators["kalecgos dps hold is active"] =
            &RaidSwpTriggerContext::kalecgos_dps_hold_is_active;

        creators["kalecgos assist tank pull hold is active"] =
            &RaidSwpTriggerContext::kalecgos_assist_tank_pull_hold_is_active;

        creators["kalecgos should manage pet aggression"] =
            &RaidSwpTriggerContext::kalecgos_should_manage_pet_aggression;

        // Brutallus
        creators["brutallus hunter should misdirect"] =
            &RaidSwpTriggerContext::brutallus_hunter_should_misdirect;

        creators["brutallus should be tanked by two"] =
            &RaidSwpTriggerContext::brutallus_should_be_tanked_by_two;

        creators["brutallus melee should stand in place"] =
            &RaidSwpTriggerContext::brutallus_melee_should_stand_in_place;

        creators["brutallus ranged should soak meteor slash"] =
            &RaidSwpTriggerContext::brutallus_ranged_should_soak_meteor_slash;

        creators["brutallus burn on non-tank"] = &RaidSwpTriggerContext::brutallus_burn_on_non_tank;

        creators["brutallus is enraged"] = &RaidSwpTriggerContext::brutallus_is_enraged;

        // Felmyst
        creators["felmyst hunter should misdirect"] =
            &RaidSwpTriggerContext::felmyst_hunter_should_misdirect;

        creators["felmyst ground phase should be tanked"] =
            &RaidSwpTriggerContext::felmyst_ground_phase_should_be_tanked;

        creators["felmyst ranged should position to dispel and flee"] =
            &RaidSwpTriggerContext::felmyst_ranged_should_position_to_dispel_and_flee;

        creators["felmyst melee should stay together"] =
            &RaidSwpTriggerContext::felmyst_melee_should_stay_together;

        creators["felmyst encapsulate on mage or paladin"] =
            &RaidSwpTriggerContext::felmyst_encapsulate_on_mage_or_paladin;

        creators["felmyst encapsulate targeting rogue"] =
            &RaidSwpTriggerContext::felmyst_encapsulate_targeting_rogue;

        creators["felmyst near encapsulated player"] =
            &RaidSwpTriggerContext::felmyst_near_encapsulated_player;

        creators["felmyst player has gas nova"] =
            &RaidSwpTriggerContext::felmyst_player_has_gas_nova;

        creators["felmyst takeoff is near"] = &RaidSwpTriggerContext::felmyst_takeoff_is_near;

        creators["felmyst air phase has started"] =
            &RaidSwpTriggerContext::felmyst_air_phase_has_started;

        creators["felmyst should avoid demonic vapor trails"] =
            &RaidSwpTriggerContext::felmyst_should_avoid_demonic_vapor_trails;

        creators["felmyst targeted by demonic vapor"] =
            &RaidSwpTriggerContext::felmyst_targeted_by_demonic_vapor;

        creators["felmyst fog of corruption is active"] =
            &RaidSwpTriggerContext::felmyst_fog_of_corruption_is_active;

        creators["felmyst melee cannot reach flying boss"] =
            &RaidSwpTriggerContext::felmyst_melee_cannot_reach_flying_boss;

        creators["felmyst player is charmed by fog"] =
            &RaidSwpTriggerContext::felmyst_player_is_charmed_by_fog;

        creators["felmyst should hold dps while landing"] =
            &RaidSwpTriggerContext::felmyst_should_hold_dps_while_landing;

        creators["felmyst landing dps hold is active"] =
            &RaidSwpTriggerContext::felmyst_landing_dps_hold_is_active;

        creators["felmyst should manage pet aggression"] =
            &RaidSwpTriggerContext::felmyst_should_manage_pet_aggression;

        // Eredar Twins
        creators["eredar twins should leave balcony"] =
            &RaidSwpTriggerContext::eredar_twins_should_leave_balcony;

        creators["eredar twins hunter should misdirect"] =
            &RaidSwpTriggerContext::eredar_twins_hunter_should_misdirect;

        creators["eredar twins sacrolash should be tanked"] =
            &RaidSwpTriggerContext::eredar_twins_sacrolash_should_be_tanked;

        creators["eredar twins alythess should be tanked"] =
            &RaidSwpTriggerContext::eredar_twins_alythess_should_be_tanked;

        creators["eredar twins ranged should stack on balcony"] =
            &RaidSwpTriggerContext::eredar_twins_ranged_should_stack_on_balcony;

        creators["eredar twins only alythess remains"] =
            &RaidSwpTriggerContext::eredar_twins_only_alythess_remains;

        creators["eredar twins alythess targets non-tank"] =
            &RaidSwpTriggerContext::eredar_twins_alythess_targets_non_tank;

        creators["eredar twins too many flame touched stacks"] =
            &RaidSwpTriggerContext::eredar_twins_too_many_flame_touched_stacks;

        creators["eredar twins should hold dps at start"] =
            &RaidSwpTriggerContext::eredar_twins_should_hold_dps_at_start;

        creators["eredar twins should focus attacks"] =
            &RaidSwpTriggerContext::eredar_twins_should_focus_attacks;

        creators["eredar twins should manage pet aggression"] =
            &RaidSwpTriggerContext::eredar_twins_should_manage_pet_aggression;

        creators["eredar twins conflagration targeting rogue"] =
            &RaidSwpTriggerContext::eredar_twins_conflagration_targeting_rogue;

        creators["eredar twins active conflagration target"] =
            &RaidSwpTriggerContext::eredar_twins_active_conflagration_target;

        creators["eredar twins conflagration target is stunned"] =
            &RaidSwpTriggerContext::eredar_twins_conflagration_target_is_stunned;

        // M'uru
        creators["m'uru hunter should misdirect"] =
            &RaidSwpTriggerContext::muru_hunter_should_misdirect;

        creators["m'uru entropius should be tanked"] =
            &RaidSwpTriggerContext::muru_entropius_should_be_tanked;

        creators["m'uru tank is attacking held m'uru"] =
            &RaidSwpTriggerContext::muru_tank_is_attacking_held_muru;

        creators["m'uru tank has nothing to tank while m'uru is held"] =
            &RaidSwpTriggerContext::muru_tank_has_nothing_to_tank_while_muru_is_held;

        creators["m'uru ranged should stack or spread"] =
            &RaidSwpTriggerContext::muru_ranged_should_stack_or_spread;

        creators["m'uru should hold dps on entropius"] =
            &RaidSwpTriggerContext::muru_should_hold_dps_on_entropius;

        creators["m'uru should assign dps priority"] =
            &RaidSwpTriggerContext::muru_should_assign_dps_priority;

        creators["m'uru void sentinel should be tanked"] =
            &RaidSwpTriggerContext::muru_void_sentinel_should_be_tanked;

        creators["m'uru entrance should be guarded"] =
            &RaidSwpTriggerContext::muru_entrance_should_be_guarded;

        creators["m'uru dark fiends spawned"] = &RaidSwpTriggerContext::muru_dark_fiends_spawned;

        creators["m'uru darkness is active"] = &RaidSwpTriggerContext::muru_darkness_is_active;

        creators["m'uru berserker has flurry"] = &RaidSwpTriggerContext::muru_berserker_has_flurry;

        creators["m'uru berserker can be disarmed"] =
            &RaidSwpTriggerContext::muru_berserker_can_be_disarmed;

        creators["m'uru fury mage casting fel fireball"] =
            &RaidSwpTriggerContext::muru_fury_mage_casting_fel_fireball;

        creators["m'uru fury mage has spell fury"] =
            &RaidSwpTriggerContext::muru_fury_mage_has_spell_fury;

        creators["m'uru void spawn available for enslave"] =
            &RaidSwpTriggerContext::muru_void_spawn_available_for_enslave;

        creators["m'uru warlock has enslaved void spawn"] =
            &RaidSwpTriggerContext::muru_warlock_has_enslaved_void_spawn;

        creators["m'uru void zone is near"] = &RaidSwpTriggerContext::muru_void_zone_is_near;

        creators["m'uru dark fiend is near"] = &RaidSwpTriggerContext::muru_dark_fiend_is_near;

        creators["m'uru the singularity is near"] =
            &RaidSwpTriggerContext::muru_the_singularity_is_near;

        creators["m'uru should manage pet aggression"] =
            &RaidSwpTriggerContext::muru_should_manage_pet_aggression;

        creators["m'uru pet should switch target"] =
            &RaidSwpTriggerContext::muru_pet_should_switch_target;

        // Kil'jaeden <The Deceiver>
        creators["kil'jaeden hands of the deceiver are active"] =
            &RaidSwpTriggerContext::kiljaeden_hands_of_the_deceiver_are_active;

        creators["kil'jaeden hands should be tanked separately"] =
            &RaidSwpTriggerContext::kiljaeden_hands_should_be_tanked_separately;

        creators["kil'jaeden hunter should misdirect"] =
            &RaidSwpTriggerContext::kiljaeden_hunter_should_misdirect;

        creators["kil'jaeden should hold dps at start"] =
            &RaidSwpTriggerContext::kiljaeden_should_hold_dps_at_start;

        creators["kil'jaeden dps hold is active"] =
            &RaidSwpTriggerContext::kiljaeden_dps_hold_is_active;

        creators["kil'jaeden should be tanked"] =
            &RaidSwpTriggerContext::kiljaeden_should_be_tanked;

        creators["kil'jaeden melee should split into two groups"] =
            &RaidSwpTriggerContext::kiljaeden_melee_should_split_into_two_groups;

        creators["kil'jaeden ranged should keep formation"] =
            &RaidSwpTriggerContext::kiljaeden_ranged_should_keep_formation;

        creators["kil'jaeden fire bloom on immunity class"] =
            &RaidSwpTriggerContext::kiljaeden_fire_bloom_on_immunity_class;

        creators["kil'jaeden casting darkness of a thousand souls"] =
            &RaidSwpTriggerContext::kiljaeden_casting_darkness_of_a_thousand_souls;

        creators["kil'jaeden dragon orb is active"] =
            &RaidSwpTriggerContext::kiljaeden_dragon_orb_is_active;

        creators["kil'jaeden bot controls dragon"] =
            &RaidSwpTriggerContext::kiljaeden_bot_controls_dragon;

        creators["kil'jaeden stale root after dragon"] =
            &RaidSwpTriggerContext::kiljaeden_stale_root_after_dragon;
    }

private:
    // Shared
    static Trigger* sunwell_no_encounter_in_progress(PlayerbotAI* botAI)
    {
        return new SunwellNoEncounterInProgressTrigger(botAI);
    }
    static Trigger* sunwell_class_roles_should_be_assigned(PlayerbotAI* botAI)
    {
        return new SunwellClassRolesShouldBeAssignedTrigger(botAI);
    }
    static Trigger* sunwell_aura_to_remove(PlayerbotAI* botAI)
    {
        return new SunwellAuraToRemoveTrigger(botAI);
    }

    // Trash
    static Trigger* volatile_fiend_self_destructs_when_near(PlayerbotAI* botAI)
    {
        return new VolatileFiendSelfDestructsWhenNearTrigger(botAI);
    }
    static Trigger* apocalypse_guard_protected_by_infernal_defense(PlayerbotAI* botAI)
    {
        return new ApocalypseGuardProtectedByInfernalDefenseTrigger(botAI);
    }

    // Kalecgos
    static Trigger* kalecgos_should_communicate_boss_health(PlayerbotAI* botAI)
    {
        return new KalecgosShouldCommunicateBossHealthTrigger(botAI);
    }
    static Trigger* kalecgos_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new SunwellHunterShouldMisdirectTrigger(
            botAI, "kalecgos hunter should misdirect", SwpHelpers::SwpBosses::DATA_KALECGOS);
    }
    static Trigger* kalecgos_requires_tank_rotation(PlayerbotAI* botAI)
    {
        return new KalecgosRequiresTankRotationTrigger(botAI);
    }
    static Trigger* kalecgos_spectral_rift_is_open(PlayerbotAI* botAI)
    {
        return new KalecgosSpectralRiftIsOpenTrigger(botAI);
    }
    static Trigger* kalecgos_ranged_should_spread_on_surface(PlayerbotAI* botAI)
    {
        return new KalecgosRangedShouldSpreadOnSurfaceTrigger(botAI);
    }
    static Trigger* kalecgos_too_many_arcane_buffet_stacks(PlayerbotAI* botAI)
    {
        return new KalecgosTooManyArcaneBuffetStacksTrigger(botAI);
    }
    static Trigger* kalecgos_tank_in_spectral_realm(PlayerbotAI* botAI)
    {
        return new KalecgosTankInSpectralRealmTrigger(botAI);
    }
    static Trigger* kalecgos_should_manage_raid_assignments(PlayerbotAI* botAI)
    {
        return new KalecgosShouldManageRaidAssignmentsTrigger(botAI);
    }
    static Trigger* kalecgos_dps_hold_is_active(PlayerbotAI* botAI)
    {
        return new KalecgosDpsHoldIsActiveTrigger(botAI);
    }
    static Trigger* kalecgos_assist_tank_pull_hold_is_active(PlayerbotAI* botAI)
    {
        return new KalecgosAssistTankPullHoldIsActiveTrigger(botAI);
    }
    static Trigger* kalecgos_should_manage_pet_aggression(PlayerbotAI* botAI)
    {
        return new KalecgosShouldManagePetAggressionTrigger(botAI);
    }

    // Brutallus
    static Trigger* brutallus_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new SunwellHunterShouldMisdirectTrigger(
            botAI, "brutallus hunter should misdirect", SwpHelpers::SwpBosses::DATA_BRUTALLUS);
    }
    static Trigger* brutallus_should_be_tanked_by_two(PlayerbotAI* botAI)
    {
        return new BrutallusShouldBeTankedByTwoTrigger(botAI);
    }
    static Trigger* brutallus_melee_should_stand_in_place(PlayerbotAI* botAI)
    {
        return new BrutallusMeleeShouldStandInPlaceTrigger(botAI);
    }
    static Trigger* brutallus_ranged_should_soak_meteor_slash(PlayerbotAI* botAI)
    {
        return new BrutallusRangedShouldSoakMeteorSlashTrigger(botAI);
    }
    static Trigger* brutallus_burn_on_non_tank(PlayerbotAI* botAI)
    {
        return new BrutallusBurnOnNonTankTrigger(botAI);
    }
    static Trigger* brutallus_is_enraged(PlayerbotAI* botAI)
    {
        return new BrutallusIsEnragedTrigger(botAI);
    }

    // Felmyst
    static Trigger* felmyst_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new FelmystHunterShouldMisdirectTrigger(botAI);
    }
    static Trigger* felmyst_ground_phase_should_be_tanked(PlayerbotAI* botAI)
    {
        return new FelmystGroundPhaseShouldBeTankedTrigger(botAI);
    }
    static Trigger* felmyst_ranged_should_position_to_dispel_and_flee(PlayerbotAI* botAI)
    {
        return new FelmystRangedShouldPositionToDispelAndFleeTrigger(botAI);
    }
    static Trigger* felmyst_melee_should_stay_together(PlayerbotAI* botAI)
    {
        return new FelmystMeleeShouldStayTogetherTrigger(botAI);
    }
    static Trigger* felmyst_encapsulate_on_mage_or_paladin(PlayerbotAI* botAI)
    {
        return new FelmystEncapsulateOnMageOrPaladinTrigger(botAI);
    }
    static Trigger* felmyst_encapsulate_targeting_rogue(PlayerbotAI* botAI)
    {
        return new FelmystEncapsulateTargetingRogueTrigger(botAI);
    }
    static Trigger* felmyst_near_encapsulated_player(PlayerbotAI* botAI)
    {
        return new FelmystNearEncapsulatedPlayerTrigger(botAI);
    }
    static Trigger* felmyst_player_has_gas_nova(PlayerbotAI* botAI)
    {
        return new FelmystPlayerHasGasNovaTrigger(botAI);
    }
    static Trigger* felmyst_takeoff_is_near(PlayerbotAI* botAI)
    {
        return new FelmystTakeoffIsNearTrigger(botAI);
    }
    static Trigger* felmyst_air_phase_has_started(PlayerbotAI* botAI)
    {
        return new FelmystAirPhaseHasStartedTrigger(botAI);
    }
    static Trigger* felmyst_should_avoid_demonic_vapor_trails(PlayerbotAI* botAI)
    {
        return new FelmystShouldAvoidDemonicVaporTrailsTrigger(botAI);
    }
    static Trigger* felmyst_targeted_by_demonic_vapor(PlayerbotAI* botAI)
    {
        return new FelmystTargetedByDemonicVaporTrigger(botAI);
    }
    static Trigger* felmyst_fog_of_corruption_is_active(PlayerbotAI* botAI)
    {
        return new FelmystFogOfCorruptionIsActiveTrigger(botAI);
    }
    static Trigger* felmyst_melee_cannot_reach_flying_boss(PlayerbotAI* botAI)
    {
        return new FelmystMeleeCannotReachFlyingBossTrigger(botAI);
    }
    static Trigger* felmyst_player_is_charmed_by_fog(PlayerbotAI* botAI)
    {
        return new FelmystPlayerIsCharmedByFogTrigger(botAI);
    }
    static Trigger* felmyst_should_hold_dps_while_landing(PlayerbotAI* botAI)
    {
        return new FelmystShouldHoldDpsWhileLandingTrigger(botAI);
    }
    static Trigger* felmyst_landing_dps_hold_is_active(PlayerbotAI* botAI)
    {
        return new FelmystLandingDpsHoldIsActiveTrigger(botAI);
    }
    static Trigger* felmyst_should_manage_pet_aggression(PlayerbotAI* botAI)
    {
        return new FelmystShouldManagePetAggressionTrigger(botAI);
    }

    // Eredar Twins
    static Trigger* eredar_twins_should_leave_balcony(PlayerbotAI* botAI)
    {
        return new EredarTwinsShouldLeaveBalconyTrigger(botAI);
    }
    static Trigger* eredar_twins_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new EredarTwinsHunterShouldMisdirectTrigger(botAI);
    }
    static Trigger* eredar_twins_sacrolash_should_be_tanked(PlayerbotAI* botAI)
    {
        return new EredarTwinsSacrolashShouldBeTankedTrigger(botAI);
    }
    static Trigger* eredar_twins_alythess_should_be_tanked(PlayerbotAI* botAI)
    {
        return new EredarTwinsAlythessShouldBeTankedTrigger(botAI);
    }
    static Trigger* eredar_twins_ranged_should_stack_on_balcony(PlayerbotAI* botAI)
    {
        return new EredarTwinsRangedShouldStackOnBalconyTrigger(botAI);
    }
    static Trigger* eredar_twins_only_alythess_remains(PlayerbotAI* botAI)
    {
        return new EredarTwinsOnlyAlythessRemainsTrigger(botAI);
    }
    static Trigger* eredar_twins_alythess_targets_non_tank(PlayerbotAI* botAI)
    {
        return new EredarTwinsAlythessTargetsNonTankTrigger(botAI);
    }
    static Trigger* eredar_twins_too_many_flame_touched_stacks(PlayerbotAI* botAI)
    {
        return new EredarTwinsTooManyFlameTouchedStacksTrigger(botAI);
    }
    static Trigger* eredar_twins_should_hold_dps_at_start(PlayerbotAI* botAI)
    {
        return new EredarTwinsShouldHoldDpsAtStartTrigger(botAI);
    }
    static Trigger* eredar_twins_should_focus_attacks(PlayerbotAI* botAI)
    {
        return new EredarTwinsShouldFocusAttacksTrigger(botAI);
    }
    static Trigger* eredar_twins_should_manage_pet_aggression(PlayerbotAI* botAI)
    {
        return new EredarTwinsShouldManagePetAggressionTrigger(botAI);
    }
    static Trigger* eredar_twins_conflagration_targeting_rogue(PlayerbotAI* botAI)
    {
        return new EredarTwinsConflagrationTargetingRogueTrigger(botAI);
    }
    static Trigger* eredar_twins_active_conflagration_target(PlayerbotAI* botAI)
    {
        return new EredarTwinsActiveConflagrationTargetTrigger(botAI);
    }
    static Trigger* eredar_twins_conflagration_target_is_stunned(PlayerbotAI* botAI)
    {
        return new EredarTwinsConflagrationTargetIsStunnedTrigger(botAI);
    }

    // M'uru
    static Trigger* muru_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new MuruHunterShouldMisdirectTrigger(botAI);
    }
    static Trigger* muru_entropius_should_be_tanked(PlayerbotAI* botAI)
    {
        return new MuruEntropiusShouldBeTankedTrigger(botAI);
    }
    static Trigger* muru_tank_is_attacking_held_muru(PlayerbotAI* botAI)
    {
        return new MuruTankIsAttackingHeldMuruTrigger(botAI);
    }
    static Trigger* muru_tank_has_nothing_to_tank_while_muru_is_held(PlayerbotAI* botAI)
    {
        return new MuruTankHasNothingToTankWhileMuruIsHeldTrigger(botAI);
    }
    static Trigger* muru_ranged_should_stack_or_spread(PlayerbotAI* botAI)
    {
        return new MuruRangedShouldStackOrSpreadTrigger(botAI);
    }
    static Trigger* muru_should_hold_dps_on_entropius(PlayerbotAI* botAI)
    {
        return new MuruShouldHoldDpsOnEntropiusTrigger(botAI);
    }
    static Trigger* muru_should_assign_dps_priority(PlayerbotAI* botAI)
    {
        return new MuruShouldAssignDpsPriorityTrigger(botAI);
    }
    static Trigger* muru_void_sentinel_should_be_tanked(PlayerbotAI* botAI)
    {
        return new MuruVoidSentinelShouldBeTankedTrigger(botAI);
    }
    static Trigger* muru_entrance_should_be_guarded(PlayerbotAI* botAI)
    {
        return new MuruEntranceShouldBeGuardedTrigger(botAI);
    }
    static Trigger* muru_dark_fiends_spawned(PlayerbotAI* botAI)
    {
        return new MuruDarkFiendsSpawnedTrigger(botAI);
    }
    static Trigger* muru_darkness_is_active(PlayerbotAI* botAI)
    {
        return new MuruDarknessIsActiveTrigger(botAI);
    }
    static Trigger* muru_berserker_has_flurry(PlayerbotAI* botAI)
    {
        return new MuruBerserkerHasFlurryTrigger(botAI);
    }
    static Trigger* muru_berserker_can_be_disarmed(PlayerbotAI* botAI)
    {
        return new MuruBerserkerCanBeDisarmedTrigger(botAI);
    }
    static Trigger* muru_fury_mage_casting_fel_fireball(PlayerbotAI* botAI)
    {
        return new MuruFuryMageCastingFelFireballTrigger(botAI);
    }
    static Trigger* muru_fury_mage_has_spell_fury(PlayerbotAI* botAI)
    {
        return new MuruFuryMageHasSpellFuryTrigger(botAI);
    }
    static Trigger* muru_void_spawn_available_for_enslave(PlayerbotAI* botAI)
    {
        return new MuruVoidSpawnAvailableForEnslaveTrigger(botAI);
    }
    static Trigger* muru_warlock_has_enslaved_void_spawn(PlayerbotAI* botAI)
    {
        return new MuruWarlockHasEnslavedVoidSpawnTrigger(botAI);
    }
    static Trigger* muru_void_zone_is_near(PlayerbotAI* botAI)
    {
        return new MuruVoidZoneIsNearTrigger(botAI);
    }
    static Trigger* muru_dark_fiend_is_near(PlayerbotAI* botAI)
    {
        return new MuruDarkFiendIsNearTrigger(botAI);
    }
    static Trigger* muru_the_singularity_is_near(PlayerbotAI* botAI)
    {
        return new MuruTheSingularityIsNearTrigger(botAI);
    }
    static Trigger* muru_should_manage_pet_aggression(PlayerbotAI* botAI)
    {
        return new MuruShouldManagePetAggressionTrigger(botAI);
    }
    static Trigger* muru_pet_should_switch_target(PlayerbotAI* botAI)
    {
        return new MuruPetShouldSwitchTargetTrigger(botAI);
    }

    // Kil'jaeden <The Deceiver>
    static Trigger* kiljaeden_hands_of_the_deceiver_are_active(PlayerbotAI* botAI)
    {
        return new KiljaedenHandsOfTheDeceiverAreActiveTrigger(botAI);
    }
    static Trigger* kiljaeden_hands_should_be_tanked_separately(PlayerbotAI* botAI)
    {
        return new KiljaedenHandsShouldBeTankedSeparatelyTrigger(botAI);
    }
    static Trigger* kiljaeden_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new KiljaedenHunterShouldMisdirectTrigger(botAI);
    }
    static Trigger* kiljaeden_should_hold_dps_at_start(PlayerbotAI* botAI)
    {
        return new KiljaedenShouldHoldDpsAtStartTrigger(botAI);
    }
    static Trigger* kiljaeden_dps_hold_is_active(PlayerbotAI* botAI)
    {
        return new KiljaedenDpsHoldIsActiveTrigger(botAI);
    }
    static Trigger* kiljaeden_should_be_tanked(PlayerbotAI* botAI)
    {
        return new KiljaedenShouldBeTankedTrigger(botAI);
    }
    static Trigger* kiljaeden_melee_should_split_into_two_groups(PlayerbotAI* botAI)
    {
        return new KiljaedenMeleeShouldSplitIntoTwoGroupsTrigger(botAI);
    }
    static Trigger* kiljaeden_ranged_should_keep_formation(PlayerbotAI* botAI)
    {
        return new KiljaedenRangedShouldKeepFormationTrigger(botAI);
    }
    static Trigger* kiljaeden_fire_bloom_on_immunity_class(PlayerbotAI* botAI)
    {
        return new KiljaedenFireBloomOnImmunityClassTrigger(botAI);
    }
    static Trigger* kiljaeden_casting_darkness_of_a_thousand_souls(PlayerbotAI* botAI)
    {
        return new KiljaedenCastingDarknessOfAThousandSoulsTrigger(botAI);
    }
    static Trigger* kiljaeden_dragon_orb_is_active(PlayerbotAI* botAI)
    {
        return new KiljaedenDragonOrbIsActiveTrigger(botAI);
    }
    static Trigger* kiljaeden_bot_controls_dragon(PlayerbotAI* botAI)
    {
        return new KiljaedenBotControlsDragonTrigger(botAI);
    }
    static Trigger* kiljaeden_stale_root_after_dragon(PlayerbotAI* botAI)
    {
        return new KiljaedenStaleRootAfterDragonTrigger(botAI);
    }
};

#endif
