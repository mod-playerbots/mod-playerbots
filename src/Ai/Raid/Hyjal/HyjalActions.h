/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HYJALACTIONS_H
#define PLAYERBOTS_HYJALACTIONS_H

#include "Action.h"
#include "AttackAction.h"
#include "HyjalHelpers.h"
#include "MovementActions.h"
#include "Position.h"
#include <optional>
#include <string>
#include <vector>

// Shared

class HyjalResetEncounterStatesAction : public Action
{
public:
    HyjalResetEncounterStatesAction(PlayerbotAI* botAI)
        : Action(botAI, "hyjal reset encounter states") {}
    bool Execute(Event event) override;
};

class HyjalRecordBossPullAction : public Action
{
public:
    HyjalRecordBossPullAction(PlayerbotAI* botAI) : Action(botAI, "hyjal record boss pull") {}
    bool Execute(Event event) override;
};

class HyjalAssistTankSelectBossAction : public Action
{
public:
    HyjalAssistTankSelectBossAction(PlayerbotAI* botAI)
        : Action(botAI, "hyjal assist tank select boss") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class HyjalMisdirectBossToMainTankAction : public Action
{
public:
    HyjalMisdirectBossToMainTankAction(
        PlayerbotAI* botAI, std::string const& name, HyjalHelpers::HyjalBosses boss)
        : Action(botAI, name), _boss(boss) {}
    bool Execute(Event event) override;

private:
    HyjalHelpers::HyjalBosses const _boss;
};

// For all five bosses. The tank stops moving the boss while below _bailBelowHealthPct health.
class HyjalMainTankPositionBossAction : public AttackAction
{
public:
    HyjalMainTankPositionBossAction(
        PlayerbotAI* botAI, std::string const& name, HyjalHelpers::HyjalBosses boss,
        Position const& position, float bailBelowHealthPct = 0.0f)
        : AttackAction(botAI, name), _boss(boss), _position(position),
          _bailBelowHealthPct(bailBelowHealthPct) {}
    bool Execute(Event event) override;

private:
    HyjalHelpers::HyjalBosses const _boss;
    Position const _position;
    float const _bailBelowHealthPct;
};

class HyjalClearDebuffWithImmunityAction : public Action
{
public:
    HyjalClearDebuffWithImmunityAction(PlayerbotAI* botAI)
        : Action(botAI, "hyjal clear debuff with immunity") {}
    bool Execute(Event event) override;
};

// Rage Winterchill

class RageWinterchillSpreadRangedInCircleAction : public MovementAction
{
public:
    RageWinterchillSpreadRangedInCircleAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "rage winterchill spread ranged in circle") {}
    bool Execute(Event event) override;
    bool ResetWinterchillPositionReached()
    {
        if (!_winterchillPositionReached && !_winterchillRingPoint)
            return false;
        _winterchillPositionReached = false;
        _winterchillRingPoint.reset();
        return true;
    }

private:
    bool _winterchillPositionReached = false;
    std::optional<Position> _winterchillRingPoint;
};

class RageWinterchillMeleeManeuverThroughDeathAndDecayAction : public MovementAction
{
public:
    RageWinterchillMeleeManeuverThroughDeathAndDecayAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "rage winterchill melee maneuver through death and decay") {}
    bool Execute(Event event) override;
};

class RageWinterchillRangedGetOutOfDeathAndDecayAction : public MovementAction
{
public:
    RageWinterchillRangedGetOutOfDeathAndDecayAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "rage winterchill ranged get out of death and decay") {}
    bool Execute(Event event) override;
};

// Anetheron

class AnetheronMisdirectBossAndInfernalsToTanksAction : public Action
{
public:
    AnetheronMisdirectBossAndInfernalsToTanksAction(PlayerbotAI* botAI)
        : Action(botAI, "anetheron misdirect boss and infernals to tanks") {}
    bool Execute(Event event) override;
};

class AnetheronSpreadRangedInCircleAction : public MovementAction
{
public:
    AnetheronSpreadRangedInCircleAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "anetheron spread ranged in circle") {}
    bool Execute(Event event) override;
    bool ResetAnetheronPositionReached()
    {
        if (!_anetheronPositionReached && !_anetheronRingPoint)
            return false;
        _anetheronPositionReached = false;
        _anetheronRingPoint.reset();
        return true;
    }

private:
    bool _anetheronPositionReached = false;
    std::optional<Position> _anetheronRingPoint;
};

class AnetheronMoveAwayFromInfernoTargetAction : public MovementAction
{
public:
    AnetheronMoveAwayFromInfernoTargetAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "anetheron move away from inferno target") {}
    bool Execute(Event event) override;
};

class AnetheronBringInfernalToInfernalTankAction : public MovementAction
{
public:
    AnetheronBringInfernalToInfernalTankAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "anetheron bring infernal to infernal tank") {}
    bool Execute(Event event) override;
};

class AnetheronGetOutOfImmolationAction : public MovementAction
{
public:
    AnetheronGetOutOfImmolationAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "anetheron get out of immolation") {}
    bool Execute(Event event) override;
};

class AnetheronInfernalTankTakePositionAction : public MovementAction
{
public:
    AnetheronInfernalTankTakePositionAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "anetheron infernal tank take position") {}
    bool Execute(Event event) override;
};

class AnetheronAssignDpsPriorityAction : public AttackAction
{
public:
    AnetheronAssignDpsPriorityAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "anetheron assign dps priority") {}
    bool Execute(Event event) override;
};

// Kaz'rogal

class KazrogalAssistTanksMoveInFrontAction : public MovementAction
{
public:
    KazrogalAssistTanksMoveInFrontAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kaz'rogal assist tanks move in front") {}
    bool Execute(Event event) override;
};

class KazrogalSpreadRangedInArcAction : public MovementAction
{
public:
    KazrogalSpreadRangedInArcAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kaz'rogal spread ranged in arc") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class KazrogalMoveAwayFromGroupAction : public MovementAction
{
public:
    KazrogalMoveAwayFromGroupAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "kaz'rogal move away from group") {}
    bool Execute(Event event) override;
    static bool IsBelowManaThreshold(AiObjectContext* botContext);
    bool ResetBelowManaThreshold()
    {
        if (!_belowManaThreshold)
            return false;
        _belowManaThreshold = false;
        return true;
    }

private:
    bool _belowManaThreshold = false;
};

class KazrogalActivateAspectOfTheViperAction : public Action
{
public:
    KazrogalActivateAspectOfTheViperAction(PlayerbotAI* botAI)
        : Action(botAI, "kaz'rogal activate aspect of the viper") {}
    bool Execute(Event event) override;
};

class KazrogalCancelImmunityAction : public Action
{
public:
    KazrogalCancelImmunityAction(PlayerbotAI* botAI) : Action(botAI, "kaz'rogal cancel immunity") {}
    bool Execute(Event event) override;
};

class KazrogalWarlockManageManaAction : public Action
{
public:
    KazrogalWarlockManageManaAction(PlayerbotAI* botAI)
        : Action(botAI, "kaz'rogal warlock manage mana") {}
    bool Execute(Event event) override;
};

// Azgalor

class AzgalorSpreadRangedAction : public MovementAction
{
public:
    AzgalorSpreadRangedAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "azgalor spread ranged") {}
    bool Execute(Event event) override;
};

class AzgalorMeleeManeuverThroughFireAction : public MovementAction
{
public:
    AzgalorMeleeManeuverThroughFireAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "azgalor melee maneuver through fire") {}
    bool Execute(Event event) override;
};

class AzgalorRangedGetOutOfRainOfFireAction : public MovementAction
{
public:
    AzgalorRangedGetOutOfRainOfFireAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "azgalor ranged get out of rain of fire") {}
    bool Execute(Event event) override;
};

class AzgalorMoveToDoomguardTankAction : public MovementAction
{
public:
    AzgalorMoveToDoomguardTankAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "azgalor move to doomguard tank") {}
    bool Execute(Event event) override;
};

// The Doomguard tank is the first assist tank, or the second when the first is Doomed.
class AzgalorTankPositionDoomguardAction : public AttackAction
{
public:
    AzgalorTankPositionDoomguardAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "azgalor tank position doomguard") {}
    bool Execute(Event event) override;
};

class AzgalorAssignDpsPriorityAction : public AttackAction
{
public:
    AzgalorAssignDpsPriorityAction(PlayerbotAI* botAI)
        : AttackAction(botAI, "azgalor assign dps priority") {}
    bool Execute(Event event) override;
};

class AzgalorCommandPetTargetAction : public Action
{
public:
    AzgalorCommandPetTargetAction(PlayerbotAI* botAI)
        : Action(botAI, "azgalor command pet target") {}
    bool Execute(Event event) override;
};

// Archimonde

class ArchimondeSetTremorTotemAction : public Action
{
public:
    ArchimondeSetTremorTotemAction(PlayerbotAI* botAI)
        : Action(botAI, "archimonde set tremor totem") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

class ArchimondeKeepAirBurstAwayFromTankAction : public MovementAction
{
public:
    ArchimondeKeepAirBurstAwayFromTankAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "archimonde keep air burst away from tank") {}
    bool Execute(Event event) override;
};

class ArchimondeSpreadRangedAction : public MovementAction
{
public:
    ArchimondeSpreadRangedAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "archimonde spread ranged") {}
    bool Execute(Event event) override;
};

class ArchimondeAvoidDoomfireAction : public MovementAction
{
public:
    ArchimondeAvoidDoomfireAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "archimonde avoid doomfire") {}
    bool Execute(Event event) override;
    bool isUseful() override;

private:
    bool GetFanEscapeStep(
        std::vector<Position> const& trail, float& stepX, float& stepY, float& stepZ);
};

#endif
