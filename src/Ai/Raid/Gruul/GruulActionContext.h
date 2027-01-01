/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GRUULACTIONCONTEXT_H
#define PLAYERBOTS_GRUULACTIONCONTEXT_H

#include "GruulActions.h"
#include "NamedObjectContext.h"

class RaidGruulsLairActionContext : public NamedObjectContext<Action>
{
public:
    RaidGruulsLairActionContext()
    {
        // Shared
        Register<GruulsLairResetEncounterStatesAction>("gruul's lair reset encounter states");
        Register<GruulsLairAssignClassRolesAction>("gruul's lair assign class roles");

        // High King Maulgar <Lord of the Ogres>
        Register<HighKingMaulgarMeleeTanksPositionBossesAction>(
            "high king maulgar melee tanks position bosses");
        Register<HighKingMaulgarMageTankAttackKroshAction>(
            "high king maulgar mage tank attack krosh");
        Register<HighKingMaulgarMoonkinTankAttackKigglerAction>(
            "high king maulgar moonkin tank attack kiggler");
        Register<HighKingMaulgarAssignDpsPriorityAction>("high king maulgar assign dps priority");
        Register<HighKingMaulgarRunAwayFromWhirlwindAction>(
            "high king maulgar run away from whirlwind");
        Register<HighKingMaulgarBackAwayFromKroshAction>("high king maulgar back away from krosh");
        Register<HighKingMaulgarBanishFelStalkerAction>("high king maulgar banish fel stalker");
        Register<HighKingMaulgarMisdirectOgresToTanksAction>(
            "high king maulgar misdirect ogres to tanks");
        Register<HighKingMaulgarCommandPetTargetAction>("high king maulgar command pet target");
        Register<HighKingMaulgarAnnounceClassRolesAction>("high king maulgar announce class roles");

        // Gruul the Dragonkiller
        Register<GruulTheDragonkillerTanksPositionBossAction>(
            "gruul the dragonkiller tanks position boss");
        Register<GruulTheDragonkillerSpreadRangedAction>("gruul the dragonkiller spread ranged");
        Register<GruulTheDragonkillerGetOutOfCaveInAction>(
            "gruul the dragonkiller get out of cave in");
        Register<GruulTheDragonkillerShatterSpreadAction>("gruul the dragonkiller shatter spread");
    }
};

#endif
