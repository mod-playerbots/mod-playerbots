/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HYJALTRIGGERCONTEXT_H
#define PLAYERBOTS_HYJALTRIGGERCONTEXT_H

#include "EncounterHelpers.h"
#include "HyjalTriggers.h"
#include "NamedObjectContext.h"

class RaidHyjalTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidHyjalTriggerContext()
    {
        // Shared
        Register<HyjalNoEncounterInProgressTrigger>("hyjal no encounter in progress");
        Register<HyjalShouldRecordBossPullTrigger>("hyjal should record boss pull");
        Register<HyjalAssistTankPullHoldIsActiveTrigger>("hyjal assist tank pull hold is active");

        // Rage Winterchill
        RegisterNamed<HyjalHunterShouldMisdirectTrigger>(
            "rage winterchill hunter should misdirect",
            HyjalHelpers::HyjalBosses::DATA_RAGE_WINTERCHILL);
        RegisterNamed<HyjalBossShouldBeTankedTrigger>(
            "rage winterchill should be tanked", HyjalHelpers::HyjalBosses::DATA_RAGE_WINTERCHILL,
            0.0f, false);
        Register<RageWinterchillRangedShouldSpreadTrigger>("rage winterchill ranged should spread");
        Register<RageWinterchillMeleeNearDeathAndDecayTrigger>(
            "rage winterchill melee near death and decay");
        Register<RageWinterchillRangedInDeathAndDecayTrigger>(
            "rage winterchill ranged in death and decay");

        // Anetheron
        Register<AnetheronHunterShouldMisdirectTrigger>("anetheron hunter should misdirect");
        RegisterNamed<HyjalBossShouldBeTankedTrigger>(
            "anetheron should be tanked", HyjalHelpers::HyjalBosses::DATA_ANETHERON);
        Register<AnetheronRangedShouldSpreadTrigger>("anetheron ranged should spread");
        Register<AnetheronNearInfernoTargetTrigger>("anetheron near inferno target");
        Register<AnetheronTargetedByInfernalTrigger>("anetheron targeted by infernal");
        Register<AnetheronInfernalsPulseImmolationTrigger>("anetheron infernals pulse immolation");
        Register<AnetheronInfernalsShouldBeTankedAwayTrigger>(
            "anetheron infernals should be tanked away");
        Register<AnetheronShouldDivideDpsTrigger>("anetheron should divide dps");

        // Kaz'rogal
        RegisterNamed<HyjalHunterShouldMisdirectTrigger>(
            "kaz'rogal hunter should misdirect", HyjalHelpers::HyjalBosses::DATA_KAZROGAL);
        RegisterNamed<HyjalBossShouldBeTankedTrigger>(
            "kaz'rogal should be tanked", HyjalHelpers::HyjalBosses::DATA_KAZROGAL);
        Register<KazrogalCanSplitMalevolentCleaveDamageTrigger>(
            "kaz'rogal can split malevolent cleave damage");
        Register<KazrogalRangedShouldAvoidWarStompTrigger>(
            "kaz'rogal ranged should avoid war stomp");
        Register<KazrogalLowOnManaTrigger>("kaz'rogal low on mana");
        Register<KazrogalHunterShouldPreserveManaTrigger>("kaz'rogal hunter should preserve mana");
        Register<KazrogalMarkOnMageOrPaladinTrigger>("kaz'rogal mark on mage or paladin");
        Register<KazrogalImmunityNoLongerNeededTrigger>("kaz'rogal immunity no longer needed");
        Register<KazrogalWarlockShouldManageManaTrigger>("kaz'rogal warlock should manage mana");

        // Azgalor
        RegisterNamed<HyjalHunterShouldMisdirectTrigger>(
            "azgalor hunter should misdirect", HyjalHelpers::HyjalBosses::DATA_AZGALOR);
        RegisterNamed<HyjalBossShouldBeTankedTrigger>(
            "azgalor should be tanked", HyjalHelpers::HyjalBosses::DATA_AZGALOR);
        Register<AzgalorRangedShouldSpreadTrigger>("azgalor ranged should spread");
        Register<AzgalorMeleeNearRainOfFireTrigger>("azgalor melee near rain of fire");
        Register<AzgalorRangedInRainOfFireTrigger>("azgalor ranged in rain of fire");
        Register<AzgalorBotIsDoomedTrigger>("azgalor bot is doomed");
        Register<AzgalorShouldControlDoomguardsTrigger>("azgalor should control doomguards");
        Register<AzgalorShouldDivideDpsTrigger>("azgalor should divide dps");
        Register<AzgalorPetShouldSwitchTargetTrigger>("azgalor pet should switch target");

        // Archimonde
        RegisterNamed<HyjalHunterShouldMisdirectTrigger>(
            "archimonde hunter should misdirect", HyjalHelpers::HyjalBosses::DATA_ARCHIMONDE);
        RegisterNamed<HyjalBossShouldBeTankedTrigger>(
            "archimonde should be tanked", HyjalHelpers::HyjalBosses::DATA_ARCHIMONDE,
            EncounterHelpers::BOSS_ENGAGED_HEALTH_PCT, false);
        Register<ArchimondeShamanShouldProtectAgainstFearTrigger>(
            "archimonde shaman should protect against fear");
        Register<ArchimondeCastingAirBurstTrigger>("archimonde casting air burst");
        Register<ArchimondeRangedShouldSpreadTrigger>("archimonde ranged should spread");
        Register<ArchimondeNearDoomfireTrigger>("archimonde near doomfire");
        Register<ArchimondeStoodInDoomfireTrigger>("archimonde stood in doomfire");
    }
};

#endif
