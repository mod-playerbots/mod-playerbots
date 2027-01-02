/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SETHACTIONS_H
#define PLAYERBOTS_SETHACTIONS_H

#include "Action.h"
#include "MovementActions.h"

// Shared

class SethekkHallsResetEncounterStatesAction : public Action
{
public:
    SethekkHallsResetEncounterStatesAction(PlayerbotAI* botAI)
        : Action(botAI, "sethekk halls reset encounter states") {}
    bool Execute(Event event) override;
};

// Trash

class TimeLostControllerMarkCharmingTotemAction : public Action
{
public:
    TimeLostControllerMarkCharmingTotemAction(PlayerbotAI* botAI)
        : Action(botAI, "time-lost controller mark charming totem") {}
    bool Execute(Event event) override;
};

class SethekkProphetSetTremorTotemAction : public Action
{
public:
    SethekkProphetSetTremorTotemAction(PlayerbotAI* botAI)
        : Action(botAI, "sethekk prophet set tremor totem") {}
    bool Execute(Event event) override;
};

// Darkweaver Syth

class DarkweaverSythMarkTargetAction : public Action
{
public:
    DarkweaverSythMarkTargetAction(PlayerbotAI* botAI)
        : Action(botAI, "darkweaver syth mark target") {}
    bool Execute(Event event) override;
};

// Anzu

class AnzuAlternateMarksOnBossAction : public Action
{
public:
    AnzuAlternateMarksOnBossAction(PlayerbotAI* botAI)
        : Action(botAI, "anzu alternate marks on boss") {}
    bool Execute(Event event) override;
};

class AnzuCastHealOverTimeSpellOnBirdSpiritAction : public Action
{
public:
    AnzuCastHealOverTimeSpellOnBirdSpiritAction(PlayerbotAI* botAI)
        : Action(botAI, "anzu cast heal over time spell on bird spirit") {}
    bool Execute(Event event) override;
    bool isUseful() override;
};

// Talon King Ikiss

class TalonKingIkissPositionTankNearPillarAction : public MovementAction
{
public:
    TalonKingIkissPositionTankNearPillarAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "talon king ikiss position tank near pillar") {}
    bool Execute(Event event) override;

    bool ResetPillarPositionReached()
    {
        bool const wasReached = _hasReachedPillarPosition;
        _hasReachedPillarPosition = false;
        return wasReached;
    }

private:
    bool _hasReachedPillarPosition = false;
};

class TalonKingIkissRangedMoveNearTankAction : public MovementAction
{
public:
    TalonKingIkissRangedMoveNearTankAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "talon king ikiss ranged move near tank") {}
    bool Execute(Event event) override;
};

class TalonKingIkissLosArcaneExplosionAction : public MovementAction
{
public:
    TalonKingIkissLosArcaneExplosionAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "talon king ikiss los arcane explosion") {}
    bool Execute(Event event) override;

private:
    bool MoveToPillarRing(float distToPillar);
    bool MoveAroundPillar();
};

class TalonKingIkissMoveWithinLosAction : public MovementAction
{
public:
    TalonKingIkissMoveWithinLosAction(PlayerbotAI* botAI)
        : MovementAction(botAI, "talon king ikiss move within los") {}
    bool Execute(Event event) override;
};

#endif
