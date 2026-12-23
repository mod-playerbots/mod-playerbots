/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ZATRIGGERCONTEXT_H
#define PLAYERBOTS_ZATRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "ZATriggers.h"

class RaidZulAmanTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidZulAmanTriggerContext()
    {
        // Shared
        creators["zul'aman no encounter in progress"] =
            &RaidZulAmanTriggerContext::zulaman_no_encounter_in_progress;

        creators["zul'aman strange gong can be rung"] =
            &RaidZulAmanTriggerContext::zulaman_strange_gong_can_be_rung;

        // Trash
        creators["amani'shi medicine man summoned ward"] =
            &RaidZulAmanTriggerContext::amanishi_medicine_man_summoned_ward;

        // Akil'zon <Eagle Avatar>
        creators["akil'zon hunter should misdirect"] =
            &RaidZulAmanTriggerContext::akilzon_hunter_should_misdirect;

        creators["akil'zon should be tanked"] =
            &RaidZulAmanTriggerContext::akilzon_should_be_tanked;

        creators["akil'zon spread for static disruption"] =
            &RaidZulAmanTriggerContext::akilzon_spread_for_static_disruption;

        creators["akil'zon electrical storm incoming"] =
            &RaidZulAmanTriggerContext::akilzon_electrical_storm_incoming;

        creators["akil'zon should track electrical storm"] =
            &RaidZulAmanTriggerContext::akilzon_should_track_electrical_storm;

        // Nalorakk <Bear Avatar>
        creators["nalorakk hunter should misdirect"] =
            &RaidZulAmanTriggerContext::nalorakk_hunter_should_misdirect;

        creators["nalorakk both forms should be tanked"] =
            &RaidZulAmanTriggerContext::nalorakk_both_forms_should_be_tanked;

        creators["nalorakk spread for surge"] =
            &RaidZulAmanTriggerContext::nalorakk_spread_for_surge;

        // Jan'alai <Dragonhawk Avatar>
        creators["jan'alai hunter should misdirect"] =
            &RaidZulAmanTriggerContext::janalai_hunter_should_misdirect;

        creators["jan'alai should be tanked"] =
            &RaidZulAmanTriggerContext::janalai_should_be_tanked;

        creators["jan'alai spread for flame breath"] =
            &RaidZulAmanTriggerContext::janalai_spread_for_flame_breath;

        creators["jan'alai fire bombing"] = &RaidZulAmanTriggerContext::janalai_fire_bombing;

        creators["jan'alai amani'shi hatchers spawned"] =
            &RaidZulAmanTriggerContext::janalai_amanishi_hatchers_spawned;

        // Halazzi <Lynx Avatar>
        creators["halazzi hunter should misdirect"] =
            &RaidZulAmanTriggerContext::halazzi_hunter_should_misdirect;

        creators["halazzi should be tanked"] = &RaidZulAmanTriggerContext::halazzi_should_be_tanked;

        creators["halazzi spirit lynx has appeared"] =
            &RaidZulAmanTriggerContext::halazzi_spirit_lynx_has_appeared;

        creators["halazzi should focus attacks"] =
            &RaidZulAmanTriggerContext::halazzi_should_focus_attacks;

        // Hex Lord Malacrass
        creators["hex lord malacrass hunter should misdirect"] =
            &RaidZulAmanTriggerContext::hex_lord_malacrass_hunter_should_misdirect;

        creators["hex lord malacrass should prioritize adds"] =
            &RaidZulAmanTriggerContext::hex_lord_malacrass_should_prioritize_adds;

        creators["hex lord malacrass channeling whirlwind"] =
            &RaidZulAmanTriggerContext::hex_lord_malacrass_channeling_whirlwind;

        creators["hex lord malacrass freezing trap placed"] =
            &RaidZulAmanTriggerContext::hex_lord_malacrass_freezing_trap_placed;

        // Zul'jin
        creators["zul'jin hunter should misdirect"] =
            &RaidZulAmanTriggerContext::zuljin_hunter_should_misdirect;

        creators["zul'jin should be tanked"] = &RaidZulAmanTriggerContext::zuljin_should_be_tanked;

        creators["zul'jin channeling whirlwind in troll form"] =
            &RaidZulAmanTriggerContext::zuljin_channeling_whirlwind_in_troll_form;

        creators["zul'jin grievous throw on group member"] =
            &RaidZulAmanTriggerContext::zuljin_grievous_throw_on_group_member;

        creators["zul'jin grievous throw on bot"] =
            &RaidZulAmanTriggerContext::zuljin_grievous_throw_on_bot;

        creators["zul'jin creeping paralysis in bear form"] =
            &RaidZulAmanTriggerContext::zuljin_creeping_paralysis_in_bear_form;

        creators["zul'jin summoning cyclones in eagle form"] =
            &RaidZulAmanTriggerContext::zuljin_summoning_cyclones_in_eagle_form;

        creators["zul'jin spread for dragonhawk aoe"] =
            &RaidZulAmanTriggerContext::zuljin_spread_for_dragonhawk_aoe;
    }

private:
    // Shared
    static Trigger* zulaman_no_encounter_in_progress(PlayerbotAI* botAI)
    {
        return new ZulAmanNoEncounterInProgressTrigger(botAI);
    }
    static Trigger* zulaman_strange_gong_can_be_rung(PlayerbotAI* botAI)
    {
        return new ZulAmanStrangeGongCanBeRungTrigger(botAI);
    }

    // Trash
    static Trigger* amanishi_medicine_man_summoned_ward(PlayerbotAI* botAI)
    {
        return new AmanishiMedicineManSummonedWardTrigger(botAI);
    }

    // Akil'zon <Eagle Avatar>
    static Trigger* akilzon_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new ZulAmanHunterShouldMisdirectTrigger(
            botAI, "akil'zon hunter should misdirect", ZaHelpers::ZaBosses::DATA_AKILZON);
    }
    static Trigger* akilzon_should_be_tanked(PlayerbotAI* botAI)
    {
        return new AkilzonShouldBeTankedTrigger(botAI);
    }
    static Trigger* akilzon_spread_for_static_disruption(PlayerbotAI* botAI)
    {
        return new AkilzonSpreadForStaticDisruptionTrigger(botAI);
    }
    static Trigger* akilzon_electrical_storm_incoming(PlayerbotAI* botAI)
    {
        return new AkilzonElectricalStormIncomingTrigger(botAI);
    }
    static Trigger* akilzon_should_track_electrical_storm(PlayerbotAI* botAI)
    {
        return new AkilzonShouldTrackElectricalStormTrigger(botAI);
    }

    // Nalorakk <Bear Avatar>
    static Trigger* nalorakk_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new ZulAmanHunterShouldMisdirectTrigger(
            botAI, "nalorakk hunter should misdirect", ZaHelpers::ZaBosses::DATA_NALORAKK);
    }
    static Trigger* nalorakk_both_forms_should_be_tanked(PlayerbotAI* botAI)
    {
        return new NalorakkBothFormsShouldBeTankedTrigger(botAI);
    }
    static Trigger* nalorakk_spread_for_surge(PlayerbotAI* botAI)
    {
        return new NalorakkSpreadForSurgeTrigger(botAI);
    }

    // Jan'alai <Dragonhawk Avatar>
    static Trigger* janalai_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new ZulAmanHunterShouldMisdirectTrigger(
            botAI, "jan'alai hunter should misdirect", ZaHelpers::ZaBosses::DATA_JANALAI);
    }
    static Trigger* janalai_should_be_tanked(PlayerbotAI* botAI)
    {
        return new JanalaiShouldBeTankedTrigger(botAI);
    }
    static Trigger* janalai_spread_for_flame_breath(PlayerbotAI* botAI)
    {
        return new JanalaiSpreadForFlameBreathTrigger(botAI);
    }
    static Trigger* janalai_fire_bombing(PlayerbotAI* botAI)
    {
        return new JanalaiFireBombingTrigger(botAI);
    }
    static Trigger* janalai_amanishi_hatchers_spawned(PlayerbotAI* botAI)
    {
        return new JanalaiAmanishiHatchersSpawnedTrigger(botAI);
    }

    // Halazzi <Lynx Avatar>
    static Trigger* halazzi_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new ZulAmanHunterShouldMisdirectTrigger(
            botAI, "halazzi hunter should misdirect", ZaHelpers::ZaBosses::DATA_HALAZZI);
    }
    static Trigger* halazzi_should_be_tanked(PlayerbotAI* botAI)
    {
        return new HalazziShouldBeTankedTrigger(botAI);
    }
    static Trigger* halazzi_spirit_lynx_has_appeared(PlayerbotAI* botAI)
    {
        return new HalazziSpiritLynxHasAppearedTrigger(botAI);
    }
    static Trigger* halazzi_should_focus_attacks(PlayerbotAI* botAI)
    {
        return new HalazziShouldFocusAttacksTrigger(botAI);
    }

    // Hex Lord Malacrass
    static Trigger* hex_lord_malacrass_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new ZulAmanHunterShouldMisdirectTrigger(
            botAI, "hex lord malacrass hunter should misdirect",
            ZaHelpers::ZaBosses::DATA_HEX_LORD_MALACRASS);
    }
    static Trigger* hex_lord_malacrass_should_prioritize_adds(PlayerbotAI* botAI)
    {
        return new HexLordMalacrassShouldPrioritizeAddsTrigger(botAI);
    }
    static Trigger* hex_lord_malacrass_channeling_whirlwind(PlayerbotAI* botAI)
    {
        return new HexLordMalacrassChannelingWhirlwindTrigger(botAI);
    }
    static Trigger* hex_lord_malacrass_freezing_trap_placed(PlayerbotAI* botAI)
    {
        return new HexLordMalacrassFreezingTrapPlacedTrigger(botAI);
    }

    // Zul'jin
    static Trigger* zuljin_hunter_should_misdirect(PlayerbotAI* botAI)
    {
        return new ZulAmanHunterShouldMisdirectTrigger(
            botAI, "zul'jin hunter should misdirect", ZaHelpers::ZaBosses::DATA_ZULJIN);
    }
    static Trigger* zuljin_should_be_tanked(PlayerbotAI* botAI)
    {
        return new ZuljinShouldBeTankedTrigger(botAI);
    }
    static Trigger* zuljin_channeling_whirlwind_in_troll_form(PlayerbotAI* botAI)
    {
        return new ZuljinChannelingWhirlwindInTrollFormTrigger(botAI);
    }
    static Trigger* zuljin_grievous_throw_on_group_member(PlayerbotAI* botAI)
    {
        return new ZuljinGrievousThrowOnGroupMemberTrigger(botAI);
    }
    static Trigger* zuljin_grievous_throw_on_bot(PlayerbotAI* botAI)
    {
        return new ZuljinGrievousThrowOnBotTrigger(botAI);
    }
    static Trigger* zuljin_creeping_paralysis_in_bear_form(PlayerbotAI* botAI)
    {
        return new ZuljinCreepingParalysisInBearFormTrigger(botAI);
    }
    static Trigger* zuljin_summoning_cyclones_in_eagle_form(PlayerbotAI* botAI)
    {
        return new ZuljinSummoningCyclonesInEagleFormTrigger(botAI);
    }
    static Trigger* zuljin_spread_for_dragonhawk_aoe(PlayerbotAI* botAI)
    {
        return new ZuljinSpreadForDragonhawkAoeTrigger(botAI);
    }
};

#endif
