/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GRUULTRIGGERCONTEXT_H
#define PLAYERBOTS_GRUULTRIGGERCONTEXT_H

#include "GruulTriggers.h"
#include "NamedObjectContext.h"

class RaidGruulsLairTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidGruulsLairTriggerContext() : NamedObjectContext<Trigger>()
    {
        // Shared
        Register<GruulsLairNoEncounterInProgressTrigger>("gruul's lair no encounter in progress");
        Register<GruulsLairClassRolesShouldBeAssignedTrigger>(
            "gruul's lair class roles should be assigned");

        // High King Maulgar <Lord of the Ogres>
        Register<HighKingMaulgarThreeOgresNeedMeleeTanksTrigger>(
            "high king maulgar three ogres need melee tanks");
        Register<HighKingMaulgarKroshNeedsMageTankTrigger>(
            "high king maulgar krosh needs mage tank");
        Register<HighKingMaulgarKigglerNeedsMoonkinTankTrigger>(
            "high king maulgar kiggler needs moonkin tank");
        Register<HighKingMaulgarShouldAssignDpsPriorityTrigger>(
            "high king maulgar should assign dps priority");
        Register<HighKingMaulgarChannelingWhirlwindTrigger>(
            "high king maulgar channeling whirlwind");
        Register<HighKingMaulgarShouldStandBackFromKroshTrigger>(
            "high king maulgar should stand back from krosh");
        Register<HighKingMaulgarWildFelStalkerSpawnedTrigger>(
            "high king maulgar wild fel stalker spawned");
        Register<HighKingMaulgarHunterShouldMisdirectTrigger>(
            "high king maulgar hunter should misdirect");
        Register<HighKingMaulgarPetShouldSwitchTargetTrigger>(
            "high king maulgar pet should switch target");

        // Gruul the Dragonkiller
        Register<GruulTheDragonkillerShouldBeTankedTrigger>(
            "gruul the dragonkiller should be tanked");
        Register<GruulTheDragonkillerRangedShouldSpreadTrigger>(
            "gruul the dragonkiller ranged should spread");
        Register<GruulTheDragonkillerBotInCaveInTrigger>("gruul the dragonkiller bot in cave in");
        Register<GruulTheDragonkillerIncomingShatterTrigger>(
            "gruul the dragonkiller incoming shatter");
    }
};

#endif
