/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MARAACTIONCONTEXT_H
#define PLAYERBOTS_MARAACTIONCONTEXT_H

#include "MaraActions.h"
#include "NamedObjectContext.h"

class VanillaDungeonMaraudonActionContext : public NamedObjectContext<Action>
{
public:
    VanillaDungeonMaraudonActionContext()
    {
        Register<MaraudonMoveAwayFromPoisonShockAction>("maraudon move away from poison shock");
        Register<MaraudonSetPetStanceAction>("maraudon set pet stance");
    }
};

#endif
