/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HYJALACTIONCONTEXT_H
#define PLAYERBOTS_HYJALACTIONCONTEXT_H

#include "HyjalActions.h"
#include "HyjalHelpers.h"
#include "NamedObjectContext.h"

class RaidHyjalActionContext : public NamedObjectContext<Action>
{
public:
    RaidHyjalActionContext()
    {
        // Shared
        Register<HyjalResetEncounterStatesAction>("hyjal reset encounter states");
        Register<HyjalRecordBossPullAction>("hyjal record boss pull");
        Register<HyjalAssistTankSelectBossAction>("hyjal assist tank select boss");
        Register<HyjalClearDebuffWithImmunityAction>("hyjal clear debuff with immunity");

        // Rage Winterchill
        RegisterNamed<HyjalMisdirectBossToMainTankAction>(
            "rage winterchill misdirect boss to main tank",
            HyjalHelpers::HyjalBosses::DATA_RAGE_WINTERCHILL);
        RegisterNamed<HyjalMainTankPositionBossAction>(
            "rage winterchill main tank position boss",
            HyjalHelpers::HyjalBosses::DATA_RAGE_WINTERCHILL,
            HyjalHelpers::WINTERCHILL_TANK_POSITION);
        Register<RageWinterchillSpreadRangedInCircleAction>(
            "rage winterchill spread ranged in circle");
        Register<RageWinterchillMeleeManeuverThroughDeathAndDecayAction>(
            "rage winterchill melee maneuver through death and decay");
        Register<RageWinterchillRangedGetOutOfDeathAndDecayAction>(
            "rage winterchill ranged get out of death and decay");

        // Anetheron
        Register<AnetheronMisdirectBossAndInfernalsToTanksAction>(
            "anetheron misdirect boss and infernals to tanks");
        RegisterNamed<HyjalMainTankPositionBossAction>(
            "anetheron main tank position boss", HyjalHelpers::HyjalBosses::DATA_ANETHERON,
            HyjalHelpers::ANETHERON_TANK_POSITION);
        Register<AnetheronSpreadRangedInCircleAction>("anetheron spread ranged in circle");
        Register<AnetheronMoveAwayFromInfernoTargetAction>(
            "anetheron move away from inferno target");
        Register<AnetheronBringInfernalToInfernalTankAction>(
            "anetheron bring infernal to infernal tank");
        Register<AnetheronGetOutOfImmolationAction>("anetheron get out of immolation");
        Register<AnetheronInfernalTankTakePositionAction>("anetheron infernal tank take position");
        Register<AnetheronAssignDpsPriorityAction>("anetheron assign dps priority");

        // Kaz'rogal
        RegisterNamed<HyjalMisdirectBossToMainTankAction>(
            "kaz'rogal misdirect boss to main tank", HyjalHelpers::HyjalBosses::DATA_KAZROGAL);
        RegisterNamed<HyjalMainTankPositionBossAction>(
            "kaz'rogal main tank position boss", HyjalHelpers::HyjalBosses::DATA_KAZROGAL,
            HyjalHelpers::KAZROGAL_TANK_POSITION);
        Register<KazrogalAssistTanksMoveInFrontAction>("kaz'rogal assist tanks move in front");
        Register<KazrogalSpreadRangedInArcAction>("kaz'rogal spread ranged in arc");
        Register<KazrogalMoveAwayFromGroupAction>("kaz'rogal move away from group");
        Register<KazrogalActivateAspectOfTheViperAction>("kaz'rogal activate aspect of the viper");
        Register<KazrogalCancelImmunityAction>("kaz'rogal cancel immunity");
        Register<KazrogalWarlockManageManaAction>("kaz'rogal warlock manage mana");

        // Azgalor
        RegisterNamed<HyjalMisdirectBossToMainTankAction>(
            "azgalor misdirect boss to main tank", HyjalHelpers::HyjalBosses::DATA_AZGALOR);
        RegisterNamed<HyjalMainTankPositionBossAction>(
            "azgalor main tank position boss", HyjalHelpers::HyjalBosses::DATA_AZGALOR,
            HyjalHelpers::AZGALOR_TANK_POSITION, HyjalHelpers::TANK_MOVE_MIN_HEALTH_PCT);
        Register<AzgalorSpreadRangedAction>("azgalor spread ranged");
        Register<AzgalorMeleeManeuverThroughFireAction>("azgalor melee maneuver through fire");
        Register<AzgalorRangedGetOutOfRainOfFireAction>("azgalor ranged get out of rain of fire");
        Register<AzgalorMoveToDoomguardTankAction>("azgalor move to doomguard tank");
        Register<AzgalorTankPositionDoomguardAction>("azgalor tank position doomguard");
        Register<AzgalorAssignDpsPriorityAction>("azgalor assign dps priority");
        Register<AzgalorCommandPetTargetAction>("azgalor command pet target");

        // Archimonde
        RegisterNamed<HyjalMisdirectBossToMainTankAction>(
            "archimonde misdirect boss to main tank", HyjalHelpers::HyjalBosses::DATA_ARCHIMONDE);
        RegisterNamed<HyjalMainTankPositionBossAction>(
            "archimonde move boss to initial position", HyjalHelpers::HyjalBosses::DATA_ARCHIMONDE,
            HyjalHelpers::ARCHIMONDE_INITIAL_POSITION, HyjalHelpers::TANK_MOVE_MIN_HEALTH_PCT);
        Register<ArchimondeSetTremorTotemAction>("archimonde set tremor totem");
        Register<ArchimondeKeepAirBurstAwayFromTankAction>(
            "archimonde keep air burst away from tank");
        Register<ArchimondeSpreadRangedAction>("archimonde spread ranged");
        Register<ArchimondeAvoidDoomfireAction>("archimonde avoid doomfire");
    }
};

#endif
