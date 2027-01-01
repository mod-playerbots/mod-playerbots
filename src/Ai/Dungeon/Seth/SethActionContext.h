/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SETHACTIONCONTEXT_H
#define PLAYERBOTS_SETHACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "SethActions.h"

class TbcDungeonSethekkHallsActionContext : public NamedObjectContext<Action>
{
public:
    TbcDungeonSethekkHallsActionContext()
    {
        Register<TimeLostControllerMarkCharmingTotemAction>(
            "time-lost controller mark charming totem");
        Register<SethekkProphetSetTremorTotemAction>("sethekk prophet set tremor totem");
        Register<DarkweaverSythMarkElementalsAction>("darkweaver syth mark elementals");
        Register<AnzuAlternateMarksOnBossAction>("anzu alternate marks on boss");
        Register<AnzuCastHealOverTimeSpellOnBirdSpiritAction>(
            "anzu cast heal over time spell on bird spirit");
        Register<TalonKingIkissPositionTankNearPillarAction>(
            "talon king ikiss position tank near pillar");
        Register<TalonKingIkissRangedMoveNearTankAction>("talon king ikiss ranged move near tank");
        Register<TalonKingIkissLosArcaneExplosionAction>("talon king ikiss los arcane explosion");
        Register<TalonKingIkissMoveWithinLosAction>("talon king ikiss move within los");
    }
};

#endif
