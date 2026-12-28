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
        creators["tempest keep no encounter in progress"] =
            &RaidTempestKeepTriggerContext::tempest_keep_no_encounter_in_progress;

        creators["tempest keep stuck falling"] =
            &RaidTempestKeepTriggerContext::tempest_keep_stuck_falling;

        creators["tempest keep class roles should be assigned"] =
            &RaidTempestKeepTriggerContext::tempest_keep_class_roles_should_be_assigned;

        creators["tempest keep shaman should protect against fear"] =
            &RaidTempestKeepTriggerContext::tempest_keep_shaman_should_protect_against_fear;

        // Trash
        creators["crimson hand centurion casting arcane flurry"] =
            &RaidTempestKeepTriggerContext::crimson_hand_centurion_casting_arcane_flurry;

        creators["bloodwarder marshal casting whirlwind"] =
            &RaidTempestKeepTriggerContext::bloodwarder_marshal_casting_whirlwind;

        // Al'ar <Phoenix God>
        creators["al'ar hunter should misdirect"] =
            &RaidTempestKeepTriggerContext::alar_hunter_should_misdirect;

        creators["al'ar flies between platforms"] =
            &RaidTempestKeepTriggerContext::alar_flies_between_platforms;

        creators["al'ar embers should be tanked"] =
            &RaidTempestKeepTriggerContext::alar_embers_should_be_tanked;

        creators["al'ar should assign non-tank target"] =
            &RaidTempestKeepTriggerContext::alar_should_assign_non_tank_target;

        creators["al'ar incoming flame quills"] =
            &RaidTempestKeepTriggerContext::alar_incoming_flame_quills;

        creators["al'ar rising from the ashes"] =
            &RaidTempestKeepTriggerContext::alar_rising_from_the_ashes;

        creators["al'ar in phase 2"] = &RaidTempestKeepTriggerContext::alar_in_phase_2;

        creators["al'ar should manage phase tracker"] =
            &RaidTempestKeepTriggerContext::alar_should_manage_phase_tracker;

        // Void Reaver
        creators["void reaver should be tanked"] =
            &RaidTempestKeepTriggerContext::void_reaver_should_be_tanked;

        creators["void reaver knock away pulls aggro to non-tanks"] =
            &RaidTempestKeepTriggerContext::void_reaver_knock_away_pulls_aggro_to_non_tanks;

        creators["void reaver ranged should stand back"] =
            &RaidTempestKeepTriggerContext::void_reaver_ranged_should_stand_back;

        creators["void reaver arcane orb is incoming"] =
            &RaidTempestKeepTriggerContext::void_reaver_arcane_orb_is_incoming;

        // High Astromancer Solarian
        creators["high astromancer solarian should be tanked"] =
            &RaidTempestKeepTriggerContext::high_astromancer_solarian_should_be_tanked;

        creators["high astromancer solarian bot has wrath of the astromancer"] =
            &RaidTempestKeepTriggerContext::
                high_astromancer_solarian_bot_has_wrath_of_the_astromancer;

        creators["high astromancer solarian solarium priests spawned"] =
            &RaidTempestKeepTriggerContext::high_astromancer_solarian_solarium_priests_spawned;

        // Kael'thas Sunstrider <Lord of the Blood Elves>
        creators["kael'thas sunstrider should wait for thaladred to approach"] =
            &RaidTempestKeepTriggerContext::
                kaelthas_sunstrider_should_wait_for_thaladred_to_approach;

        creators["kael'thas sunstrider should wait for next enemy"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_should_wait_for_next_enemy;

        creators["kael'thas sunstrider bear tank should shift"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_bear_tank_should_shift;

        creators["kael'thas sunstrider should wait for thaladred to revive"] =
            &RaidTempestKeepTriggerContext::
                kaelthas_sunstrider_should_wait_for_thaladred_to_revive;

        creators["kael'thas sunstrider chased by thaladred"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_chased_by_thaladred;

        creators["kael'thas sunstrider thaladred is closing in"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_thaladred_is_closing_in;

        creators["kael'thas sunstrider ranged should stand clear of thaladred"] =
            &RaidTempestKeepTriggerContext::
                kaelthas_sunstrider_ranged_should_stand_clear_of_thaladred;

        creators["kael'thas sunstrider sanguinar or telonicus should be tanked"] =
            &RaidTempestKeepTriggerContext::
                kaelthas_sunstrider_sanguinar_or_telonicus_should_be_tanked;

        creators["kael'thas sunstrider capernian should be tanked by warlock"] =
            &RaidTempestKeepTriggerContext::
                kaelthas_sunstrider_capernian_should_be_tanked_by_warlock;

        creators["kael'thas sunstrider should stand back from capernian"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_should_stand_back_from_capernian;

        creators["kael'thas sunstrider should hold phase 3 positions"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_should_hold_phase_3_positions;

        creators["kael'thas sunstrider assigned tank should be healed"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_assigned_tank_should_be_healed;

        creators["kael'thas sunstrider should assign advisor dps priority"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_should_assign_advisor_dps_priority;

        creators["kael'thas sunstrider should manage advisor dps timer"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_should_manage_advisor_dps_timer;

        creators["kael'thas sunstrider legendary weapons are alive"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_legendary_weapons_are_alive;

        creators["kael'thas sunstrider devastation should be tanked"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_devastation_should_be_tanked;

        creators["kael'thas sunstrider legendary weapons should be looted"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_legendary_weapons_should_be_looted;

        creators["kael'thas sunstrider legendary weapon should be equipped"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_legendary_weapon_should_be_equipped;

        creators["kael'thas sunstrider legendary weapon should be used"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_legendary_weapon_should_be_used;

        creators["kael'thas sunstrider hunter should make nether spikes"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_hunter_should_make_nether_spikes;

        creators["kael'thas sunstrider legendary weapons were lost"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_legendary_weapons_were_lost;

        creators["kael'thas sunstrider should record pull"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_should_record_pull;

        creators["kael'thas sunstrider assist tank pull hold is active"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_assist_tank_pull_hold_is_active;

        creators["kael'thas sunstrider flame strike is near"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_flame_strike_is_near;

        creators["kael'thas sunstrider has entered the fight"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_has_entered_the_fight;

        creators["kael'thas sunstrider raid member is mind controlled"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_raid_member_is_mind_controlled;

        creators["kael'thas sunstrider in gravity lapse phase"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_in_gravity_lapse_phase;

        creators["kael'thas sunstrider should manage pet aggression"] =
            &RaidTempestKeepTriggerContext::kaelthas_sunstrider_should_manage_pet_aggression;
    }

private:
    // Shared
    static Trigger* tempest_keep_no_encounter_in_progress(PlayerbotAI* botAI)
    {
        return new TempestKeepNoEncounterInProgressTrigger(botAI);
    }
    static Trigger* tempest_keep_stuck_falling(PlayerbotAI* botAI)
    {
        return new TempestKeepStuckFallingTrigger(botAI);
    }
    static Trigger* tempest_keep_class_roles_should_be_assigned(PlayerbotAI* botAI)
    {
        return new TempestKeepClassRolesShouldBeAssignedTrigger(botAI);
    }
    static Trigger* tempest_keep_shaman_should_protect_against_fear(PlayerbotAI* botAI)
    {
        return new TempestKeepShamanShouldProtectAgainstFearTrigger(botAI);
    }

    // Trash
    static Trigger* crimson_hand_centurion_casting_arcane_flurry(PlayerbotAI* botAI)
    {
        return new CrimsonHandCenturionCastingArcaneFlurryTrigger(botAI);
    }
    static Trigger* bloodwarder_marshal_casting_whirlwind(PlayerbotAI* botAI)
    {
        return new BloodwarderMarshalCastingWhirlwindTrigger(botAI);
    }

    // Al'ar <Phoenix God>
    static Trigger* alar_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new AlarHunterShouldMisdirectTrigger(botAI);
    }
    static Trigger* alar_flies_between_platforms(PlayerbotAI* botAI)
    {
        return new AlarFliesBetweenPlatformsTrigger(botAI);
    }
    static Trigger* alar_embers_should_be_tanked(PlayerbotAI* botAI)
    {
        return new AlarEmbersShouldBeTankedTrigger(botAI);
    }
    static Trigger* alar_should_assign_non_tank_target(PlayerbotAI* botAI)
    {
        return new AlarShouldAssignNonTankTargetTrigger(botAI);
    }
    static Trigger* alar_incoming_flame_quills(PlayerbotAI* botAI)
    {
        return new AlarIncomingFlameQuillsTrigger(botAI);
    }
    static Trigger* alar_rising_from_the_ashes(PlayerbotAI* botAI)
    {
        return new AlarRisingFromTheAshesTrigger(botAI);
    }
    static Trigger* alar_in_phase_2(PlayerbotAI* botAI)
    {
        return new AlarInPhase2Trigger(botAI);
    }
    static Trigger* alar_should_manage_phase_tracker(PlayerbotAI* botAI)
    {
        return new AlarShouldManagePhaseTrackerTrigger(botAI);
    }

    // Void Reaver
    static Trigger* void_reaver_should_be_tanked(PlayerbotAI* botAI)
    {
        return new VoidReaverShouldBeTankedTrigger(botAI);
    }
    static Trigger* void_reaver_knock_away_pulls_aggro_to_non_tanks(PlayerbotAI* botAI)
    {
        return new VoidReaverKnockAwayPullsAggroToNonTanksTrigger(botAI);
    }
    static Trigger* void_reaver_ranged_should_stand_back(PlayerbotAI* botAI)
    {
        return new VoidReaverRangedShouldStandBackTrigger(botAI);
    }
    static Trigger* void_reaver_arcane_orb_is_incoming(PlayerbotAI* botAI)
    {
        return new VoidReaverArcaneOrbIsIncomingTrigger(botAI);
    }

    // High Astromancer Solarian
    static Trigger* high_astromancer_solarian_should_be_tanked(PlayerbotAI* botAI)
    {
        return new HighAstromancerSolarianShouldBeTankedTrigger(botAI);
    }
    static Trigger* high_astromancer_solarian_bot_has_wrath_of_the_astromancer(PlayerbotAI* botAI)
    {
        return new HighAstromancerSolarianBotHasWrathOfTheAstromancerTrigger(botAI);
    }
    static Trigger* high_astromancer_solarian_solarium_priests_spawned(PlayerbotAI* botAI)
    {
        return new HighAstromancerSolarianSolariumPriestsSpawnedTrigger(botAI);
    }

    // Kael'thas Sunstrider <Lord of the Blood Elves>
    static Trigger* kaelthas_sunstrider_should_wait_for_thaladred_to_approach(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderShouldWaitForThaladredToApproachTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_should_wait_for_next_enemy(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderShouldWaitForNextEnemyTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_bear_tank_should_shift(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderBearTankShouldShiftTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_should_wait_for_thaladred_to_revive(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderShouldWaitForThaladredToReviveTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_chased_by_thaladred(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderChasedByThaladredTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_thaladred_is_closing_in(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderThaladredIsClosingInTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_ranged_should_stand_clear_of_thaladred(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderRangedShouldStandClearOfThaladredTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_sanguinar_or_telonicus_should_be_tanked(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderSanguinarOrTelonicusShouldBeTankedTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_capernian_should_be_tanked_by_warlock(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderCapernianShouldBeTankedByWarlockTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_should_stand_back_from_capernian(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderShouldStandBackFromCapernianTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_should_hold_phase_3_positions(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderShouldHoldPhase3PositionsTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_assigned_tank_should_be_healed(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderAssignedTankShouldBeHealedTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_should_assign_advisor_dps_priority(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderShouldAssignAdvisorDpsPriorityTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_should_manage_advisor_dps_timer(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderShouldManageAdvisorDpsTimerTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_legendary_weapons_are_alive(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderLegendaryWeaponsAreAliveTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_devastation_should_be_tanked(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderDevastationShouldBeTankedTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_legendary_weapons_should_be_looted(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderLegendaryWeaponsShouldBeLootedTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_legendary_weapon_should_be_equipped(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderLegendaryWeaponShouldBeEquippedTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_legendary_weapon_should_be_used(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderLegendaryWeaponShouldBeUsedTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_hunter_should_make_nether_spikes(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderHunterShouldMakeNetherSpikesTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_legendary_weapons_were_lost(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderLegendaryWeaponsWereLostTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_should_record_pull(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderShouldRecordPullTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_assist_tank_pull_hold_is_active(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderAssistTankPullHoldIsActiveTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_flame_strike_is_near(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderFlameStrikeIsNearTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_has_entered_the_fight(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderHasEnteredTheFightTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_raid_member_is_mind_controlled(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderRaidMemberIsMindControlledTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_in_gravity_lapse_phase(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderInGravityLapsePhaseTrigger(botAI);
    }
    static Trigger* kaelthas_sunstrider_should_manage_pet_aggression(PlayerbotAI* botAI)
    {
        return new KaelthasSunstriderShouldManagePetAggressionTrigger(botAI);
    }
};

#endif
