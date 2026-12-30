/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_KARAACTIONCONTEXT_H
#define PLAYERBOTS_KARAACTIONCONTEXT_H

#include "KaraActions.h"
#include "NamedObjectContext.h"

class RaidKarazhanActionContext : public NamedObjectContext<Action>
{
public:
    RaidKarazhanActionContext()
    {
        // Shared
        Register<KarazhanResetEncounterStatesAction>("karazhan reset encounter states");
        Register<KarazhanSetTremorTotemAction>("karazhan set tremor totem");

        // Trash (Mana Warps)
        Register<ManaWarpCastStunSpellAction>("mana warp cast stun spell");
        Register<ManaWarpStandByToStunAction>("mana warp stand by to stun");

        // Attumen the Huntsman
        Register<AttumenTheHuntsmanAssistTankPositionUnmountedAction>(
            "attumen the huntsman assist tank position unmounted");
        Register<AttumenTheHuntsmanAttackMidnightAction>("attumen the huntsman attack midnight");
        Register<AttumenTheHuntsmanTankPositionMountedAction>(
            "attumen the huntsman tank position mounted");
        Register<AttumenTheHuntsmanStackBehindAction>("attumen the huntsman stack behind");
        Register<AttumenTheHuntsmanStopAttackingAction>("attumen the huntsman stop attacking");
        Register<AttumenTheHuntsmanSelectTargetForHoldAction>(
            "attumen the huntsman select target for hold");
        Register<AttumenTheHuntsmanManageDpsTimerAction>("attumen the huntsman manage dps timer");

        // Moroes <Tower Steward>
        Register<MoroesMarkTargetAction>("moroes mark target");

        // Maiden of Virtue
        Register<MaidenOfVirtueTankPositionBossAction>("maiden of virtue tank position boss");
        Register<MaidenOfVirtueMoveBossToStunnedHealerAction>(
            "maiden of virtue move boss to stunned healer");
        Register<MaidenOfVirtuePositionRangedBetweenPillarsAction>(
            "maiden of virtue position ranged between pillars");
        Register<MaidenOfVirtueSetGroundingTotemAction>("maiden of virtue set grounding totem");

        // The Big Bad Wolf
        Register<BigBadWolfTankPositionBossAction>("big bad wolf tank position boss");
        Register<BigBadWolfRedHoodUseEscapeAbilityAction>(
            "big bad wolf red hood use escape ability");
        Register<BigBadWolfRedHoodRunAwayAction>("big bad wolf red hood run away");
        Register<BigBadWolfProtectRedHoodAction>("big bad wolf protect red hood");

        // Romulo and Julianne
        Register<RomuloAndJulianneSkullHigherHealthAction>(
            "romulo and julianne skull higher health");
        Register<JulianneLeaveCombatForFakeDeathAction>("julianne leave combat for fake death");

        // The Wizard of Oz
        Register<WizardOfOzMarkTargetAction>("wizard of oz mark target");
        Register<WizardOfOzCastScorchOnStrawmanAction>("wizard of oz cast scorch on strawman");

        // The Curator
        Register<TheCuratorMarkAstralFlareAction>("the curator mark astral flare");
        Register<TheCuratorTankPositionBossAction>("the curator tank position boss");
        Register<TheCuratorSpreadRangedAction>("the curator spread ranged");

        // Terestian Illhoof
        Register<TerestianIllhoofMarkTargetAction>("terestian illhoof mark target");

        // Shade of Aran
        Register<ShadeOfAranRunAwayFromArcaneExplosionAction>(
            "shade of aran run away from arcane explosion");
        Register<ShadeOfAranMoveBehindBlizzardAction>("shade of aran move behind blizzard");
        Register<ShadeOfAranStopMovingAction>("shade of aran stop moving");
        Register<ShadeOfAranMarkElementalAction>("shade of aran mark elemental");
        Register<ShadeOfAranRangedMaintainDistanceAction>("shade of aran ranged maintain distance");

        // Netherspite
        Register<NetherspiteBlockRedBeamAction>("netherspite block red beam");
        Register<NetherspiteBlockBlueOrGreenBeamAction>("netherspite block blue or green beam");
        Register<NetherspiteWaitToBlockBeamAction>("netherspite wait to block beam");
        Register<NetherspiteMoveBetweenBlueAndGreenBeamsAction>(
            "netherspite move between blue and green beams");
        Register<NetherspiteMoveToBanishSlotAction>("netherspite move to banish slot");
        Register<NetherspiteStopAttackingAction>("netherspite stop attacking");
        Register<NetherspiteSelectTargetForHoldAction>("netherspite select target for hold");
        Register<NetherspiteSetPetStanceAction>("netherspite set pet stance");
        Register<NetherspiteManageTimersAndTrackersAction>(
            "netherspite manage timers and trackers");

        // Prince Malchezaar
        Register<PrinceMalchezaarEnfeebledBotRunToSafetyAction>(
            "prince malchezaar enfeebled bot run to safety");
        Register<PrinceMalchezaarMoveClearOfHazardsAction>(
            "prince malchezaar move clear of hazards");
        Register<PrinceMalchezaarTankPositionBossAction>("prince malchezaar tank position boss");

        // Nightbane
        Register<NightbaneTankPositionBossAction>("nightbane tank position boss");
        Register<NightbaneRangedMoveFromCharredEarthAction>(
            "nightbane ranged move from charred earth");
        Register<NightbaneMeleeMoveFromCharredEarthAction>(
            "nightbane melee move from charred earth");
        Register<NightbaneSetPetStanceAction>("nightbane set pet stance");
        Register<NightbaneStopAttackingAction>("nightbane stop attacking");
        Register<NightbaneSelectTargetForHoldAction>("nightbane select target for hold");
        Register<NightbaneStackAwayFromRainOfBonesAction>(
            "nightbane stack away from rain of bones");
        Register<NightbaneLeaveCombatForLandingAction>("nightbane leave combat for landing");
        Register<NightbaneManageTimersAndTrackersAction>("nightbane manage timers and trackers");
    }
};

#endif
