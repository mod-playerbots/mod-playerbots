/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_BWLTRIGGERCONTEXT_H
#define PLAYERBOTS_BWLTRIGGERCONTEXT_H

#include "BWLTriggers.h"
#include "BossAuraTriggers.h"
#include "NamedObjectContext.h"

class RaidBwlTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidBwlTriggerContext()
    {
        creators["bwl suppression device"] = &RaidBwlTriggerContext::bwl_suppression_device;

        creators["bwl razorgore fire resistance"] = &RaidBwlTriggerContext::bwl_razorgore_fire_resistance_trigger;
        creators["bwl razorgore not mind controlled"] = &RaidBwlTriggerContext::bwl_razorgore_not_mind_controlled;

        creators["bwl vaelastrasz fire resistance"] = &RaidBwlTriggerContext::bwl_vaelastrasz_fire_resistance_trigger;
        creators["bwl vaelastrasz positioning"] = &RaidBwlTriggerContext::bwl_vaelastrasz_positioning;
        creators["bwl vaelastrasz burning adrenaline"] = &RaidBwlTriggerContext::bwl_vaelastrasz_burning_adrenaline;

        creators["bwl broodlord fire resistance"] = &RaidBwlTriggerContext::bwl_broodlord_fire_resistance_trigger;
        creators["bwl broodlord ranged too close"] = &RaidBwlTriggerContext::bwl_broodlord_ranged_too_close;

        creators["bwl firemaw fire resistance"] = &RaidBwlTriggerContext::bwl_firemaw_fire_resistance_trigger;
        creators["bwl firemaw not victim"] = &RaidBwlTriggerContext::bwl_firemaw_not_victim;
        creators["bwl ebonroc not victim"] = &RaidBwlTriggerContext::bwl_ebonroc_not_victim;
        creators["bwl ebonroc shadow tank swap"] = &RaidBwlTriggerContext::bwl_ebonroc_shadow_tank_swap;
        creators["bwl flamegor fire resistance"] = &RaidBwlTriggerContext::bwl_flamegor_fire_resistance_trigger;
        creators["bwl flamegor not victim"] = &RaidBwlTriggerContext::bwl_flamegor_not_victim;

        creators["bwl chromaggus fire resistance"] = &RaidBwlTriggerContext::bwl_chromaggus_fire_resistance_trigger;
        creators["bwl affliction bronze"] = &RaidBwlTriggerContext::bwl_affliction_bronze;

        creators["bwl nefarian positioning"] = &RaidBwlTriggerContext::bwl_nefarian_positioning;
        creators["bwl nefarian wild magic"] = &RaidBwlTriggerContext::bwl_nefarian_wild_magic;
        creators["bwl nefarian corrupted totem"] = &RaidBwlTriggerContext::bwl_nefarian_corrupted_totem;

        creators["bwl death talon wyrmguard track"] = &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_track;
        creators["bwl death talon wyrmguard pull tagged"] =
            &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_pull_tagged;
        creators["bwl death talon wyrmguard mark"] = &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_mark;
        creators["bwl death talon wyrmguard reset"] = &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_reset;
        creators["bwl death talon wyrmguard hold active"] =
            &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_hold_active;
        creators["bwl death talon wyrmguard take"] = &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_take;
        creators["bwl death talon wyrmguard tank spread"] =
            &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_tank_spread;
        creators["bwl death talon wyrmguard pull back"] = &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_pull_back;
        creators["bwl death talon wyrmguard take position"] =
            &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_take_position;
        creators["bwl death talon wyrmguard wait follow"] =
            &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_wait_follow;
        creators["bwl death talon wyrmguard ebonroc call"] =
            &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_ebonroc_call;
        creators["bwl death talon wyrmguard ranged"] = &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_ranged;
        creators["bwl death talon wyrmguard bear form"] = &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_bear_form;
        creators["bwl death talon wyrmguard defensive stance"] =
            &RaidBwlTriggerContext::bwl_death_talon_wyrmguard_defensive_stance;
    }

private:
    static Trigger* bwl_suppression_device(PlayerbotAI* botAI) { return new BwlSuppressionDeviceTrigger(botAI); }
    static Trigger* bwl_razorgore_fire_resistance_trigger(PlayerbotAI* botAI) { return new BossFireResistanceTrigger(botAI, "razorgore the untamed"); }
    static Trigger* bwl_razorgore_not_mind_controlled(PlayerbotAI* botAI) { return new BwlRazorgoreNotMindControlledTrigger(botAI); }
    static Trigger* bwl_vaelastrasz_fire_resistance_trigger(PlayerbotAI* botAI) { return new BossFireResistanceTrigger(botAI, "vaelastrasz the corrupt"); }
    static Trigger* bwl_vaelastrasz_positioning(PlayerbotAI* botAI) { return new BwlVaelastraszPositioningTrigger(botAI); }
    static Trigger* bwl_vaelastrasz_burning_adrenaline(PlayerbotAI* botAI) { return new BwlVaelastraszBurningAdrenalineTrigger(botAI); }
    static Trigger* bwl_broodlord_fire_resistance_trigger(PlayerbotAI* botAI) { return new BossFireResistanceTrigger(botAI, "broodlord lashlayer"); }
    static Trigger* bwl_broodlord_ranged_too_close(PlayerbotAI* botAI) { return new BwlBroodlordRangedTooCloseTrigger(botAI); }
    static Trigger* bwl_firemaw_fire_resistance_trigger(PlayerbotAI* botAI) { return new BossFireResistanceTrigger(botAI, "firemaw"); }
    static Trigger* bwl_firemaw_not_victim(PlayerbotAI* botAI) { return new BwlBlackDrakeNotVictimTrigger(botAI, "firemaw"); }
    static Trigger* bwl_ebonroc_not_victim(PlayerbotAI* botAI) { return new BwlBlackDrakeNotVictimTrigger(botAI, "ebonroc"); }
    static Trigger* bwl_flamegor_fire_resistance_trigger(PlayerbotAI* botAI) { return new BossFireResistanceTrigger(botAI, "flamegor"); }
    static Trigger* bwl_ebonroc_shadow_tank_swap(PlayerbotAI* botAI)
    {
        return new BwlEbonrocShadowTankSwapTrigger(botAI);
    }
    static Trigger* bwl_flamegor_not_victim(PlayerbotAI* botAI) { return new BwlBlackDrakeNotVictimTrigger(botAI, "flamegor"); }
    static Trigger* bwl_chromaggus_fire_resistance_trigger(PlayerbotAI* botAI) { return new BossFireResistanceTrigger(botAI, "chromaggus"); }
    static Trigger* bwl_affliction_bronze(PlayerbotAI* botAI) { return new BwlAfflictionBronzeTrigger(botAI); }
    static Trigger* bwl_nefarian_wild_magic(PlayerbotAI* botAI) { return new BwlNefarianWildMagicTrigger(botAI); }
    static Trigger* bwl_nefarian_positioning(PlayerbotAI* botAI) { return new BwlNefarianPositioningTrigger(botAI); }
    static Trigger* bwl_nefarian_corrupted_totem(PlayerbotAI* botAI) { return new BwlNefarianCorruptedTotemTrigger(botAI); }
    static Trigger* bwl_death_talon_wyrmguard_track(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardTrackTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_pull_tagged(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardPullTaggedTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_mark(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardMarkTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_reset(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardResetTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_hold_active(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardHoldActiveTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_take(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardTakeTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_tank_spread(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardTankSpreadTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_pull_back(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardPullBackTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_take_position(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardTakePositionTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_wait_follow(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardWaitFollowTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_ebonroc_call(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardEbonrocCallTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_ranged(PlayerbotAI* botAI) { return new BwlDeathTalonWyrmguardRangedTrigger(botAI); }
    static Trigger* bwl_death_talon_wyrmguard_bear_form(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardBearFormTrigger(botAI);
    }
    static Trigger* bwl_death_talon_wyrmguard_defensive_stance(PlayerbotAI* botAI)
    {
        return new BwlDeathTalonWyrmguardDefensiveStanceTrigger(botAI);
    }
};

#endif
