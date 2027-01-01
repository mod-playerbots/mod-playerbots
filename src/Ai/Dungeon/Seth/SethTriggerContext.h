/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SETHTRIGGERCONTEXT_H
#define PLAYERBOTS_SETHTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "SethTriggers.h"

class TbcDungeonSethekkHallsTriggerContext : public NamedObjectContext<Trigger>
{
public:
    TbcDungeonSethekkHallsTriggerContext()
    {
        Register<TimeLostControllerDropsCharmingTotemTrigger>(
            "time-lost controller drops charming totem");
        Register<SethekkProphetCastsFearTrigger>("sethekk prophet casts fear");
        Register<DarkweaverSythBossSummonsElementalsTrigger>(
            "darkweaver syth boss summons elementals");
        Register<AnzuEncounterHasTwoPhasesTrigger>("anzu encounter has two phases");
        Register<AnzuBirdSpiritsProvideBuffsTrigger>("anzu bird spirits provide buffs");
        Register<TalonKingIkissRangedShouldStayNearTankTrigger>(
            "talon king ikiss ranged should stay near tank");
        Register<TalonKingIkissShouldBeTankedTrigger>("talon king ikiss should be tanked");
        Register<TalonKingIkissBossCastingArcaneExplosionTrigger>(
            "talon king ikiss boss casting arcane explosion");
        Register<TalonKingIkissOutOfLosTrigger>("talon king ikiss out of los");
    }
};

#endif
