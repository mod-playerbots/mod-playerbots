/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_KARATRIGGERCONTEXT_H
#define PLAYERBOTS_KARATRIGGERCONTEXT_H

#include "KaraTriggers.h"
#include "NamedObjectContext.h"

class RaidKarazhanTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidKarazhanTriggerContext()
    {
        // Shared
        Register<KarazhanNoEncounterInProgressTrigger>("karazhan no encounter in progress");
        Register<KarazhanShamanShouldProtectAgainstFearTrigger>(
            "karazhan shaman should protect against fear");

        // Trash (Mana Warps)
        Register<ManaWarpIncomingWarpBreachTrigger>("mana warp incoming warp breach");
        Register<ManaWarpTargetAtLowHealthTrigger>("mana warp target at low health");

        // Attumen the Huntsman
        Register<AttumenTheHuntsmanUnmountedShouldBeTankedTrigger>(
            "attumen the huntsman unmounted should be tanked");
        Register<AttumenTheHuntsmanMidnightShouldBeFocusedTrigger>(
            "attumen the huntsman midnight should be focused");
        Register<AttumenTheHuntsmanMountedShouldBeTankedTrigger>(
            "attumen the huntsman mounted should be tanked");
        Register<AttumenTheHuntsmanShouldStackBehindTrigger>(
            "attumen the huntsman should stack behind");
        Register<AttumenTheHuntsmanShouldHoldDpsTrigger>("attumen the huntsman should hold dps");
        Register<AttumenTheHuntsmanShouldManageDpsTimerTrigger>(
            "attumen the huntsman should manage dps timer");

        // Moroes <Tower Steward>
        Register<MoroesShouldPrioritizeGuestsTrigger>("moroes should prioritize guests");

        // Maiden of Virtue
        Register<MaidenOfVirtueShouldBeTankedTrigger>("maiden of virtue should be tanked");
        Register<MaidenOfVirtueShouldBreakRepentanceTrigger>(
            "maiden of virtue should break repentance");
        Register<MaidenOfVirtueRangedShouldSpreadTrigger>("maiden of virtue ranged should spread");
        Register<MaidenOfVirtueShamanShouldGroundHolyFireTrigger>(
            "maiden of virtue shaman should ground holy fire");

        // The Big Bad Wolf
        Register<BigBadWolfShouldBeTankedTrigger>("big bad wolf should be tanked");
        Register<BigBadWolfChasesRedHoodTrigger>("big bad wolf chases red hood");
        Register<BigBadWolfVictimHasRedHoodTrigger>("big bad wolf victim has red hood");

        // Romulo and Julianne
        Register<RomuloAndJulianneShouldDieTogetherTrigger>(
            "romulo and julianne should die together");
        Register<JulianneDrinkingPoisonTrigger>("julianne drinking poison");

        // The Wizard of Oz
        Register<WizardOfOzShouldPrioritizeTargetsTrigger>(
            "wizard of oz should prioritize targets");
        Register<WizardOfOzMageShouldBurnStrawmanTrigger>("wizard of oz mage should burn strawman");

        // The Curator
        Register<TheCuratorShouldPrioritizeAstralFlaresTrigger>(
            "the curator should prioritize astral flares");
        Register<TheCuratorShouldBeTankedTrigger>("the curator should be tanked");
        Register<TheCuratorRangedShouldSpreadTrigger>("the curator ranged should spread");

        // Terestian Illhoof
        Register<TerestianIllhoofShouldPrioritizeTargetsTrigger>(
            "terestian illhoof should prioritize targets");

        // Shade of Aran
        Register<ShadeOfAranCastingArcaneExplosionTrigger>(
            "shade of aran casting arcane explosion");
        Register<ShadeOfAranRangedInBlizzardTrigger>("shade of aran ranged in blizzard");
        Register<ShadeOfAranFlameWreathActiveTrigger>("shade of aran flame wreath active");
        Register<ShadeOfAranShouldPrioritizeElementalsTrigger>(
            "shade of aran should prioritize elementals");
        Register<ShadeOfAranRangedShouldMaintainDistanceTrigger>(
            "shade of aran ranged should maintain distance");

        // Netherspite
        Register<NetherspiteShouldBlockRedBeamTrigger>("netherspite should block red beam");
        Register<NetherspiteShouldBlockBlueOrGreenBeamTrigger>(
            "netherspite should block blue or green beam");
        Register<NetherspiteNextBeamBlockerShouldPrepareTrigger>(
            "netherspite next beam blocker should prepare");
        Register<NetherspiteShouldStandBetweenBeamsTrigger>(
            "netherspite should stand between beams");
        Register<NetherspiteShouldSpreadForNetherbreathTrigger>(
            "netherspite should spread for netherbreath");
        Register<NetherspiteShouldHoldDpsTrigger>("netherspite should hold dps");
        Register<NetherspiteShouldManagePetAggressionTrigger>(
            "netherspite should manage pet aggression");
        Register<NetherspiteShouldManageTimersAndTrackersTrigger>(
            "netherspite should manage timers and trackers");

        // Prince Malchezaar
        Register<PrinceMalchezaarBotIsEnfeebledTrigger>("prince malchezaar bot is enfeebled");
        Register<PrinceMalchezaarNearHazardTrigger>("prince malchezaar near hazard");
        Register<PrinceMalchezaarShouldBeTankedTrigger>("prince malchezaar should be tanked");

        // Nightbane
        Register<NightbaneShouldBeTankedTrigger>("nightbane should be tanked");
        Register<NightbaneRangedShouldAvoidCharredEarthTrigger>(
            "nightbane ranged should avoid charred earth");
        Register<NightbaneMeleeShouldAvoidCharredEarthTrigger>(
            "nightbane melee should avoid charred earth");
        Register<NightbaneShouldManagePetAggressionTrigger>(
            "nightbane should manage pet aggression");
        Register<NightbaneShouldHoldDpsTrigger>("nightbane should hold dps");
        Register<NightbaneInFlightPhaseTrigger>("nightbane in flight phase");
        Register<NightbaneInLandingPhaseTrigger>("nightbane in landing phase");
        Register<NightbaneShouldManageTimersAndTrackersTrigger>(
            "nightbane should manage timers and trackers");
    }
};

#endif
