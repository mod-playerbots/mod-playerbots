/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_UKACTIONCONTEXT_H
#define PLAYERBOTS_UKACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "UKActions.h"

class WotlkDungeonUKActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonUKActionContext()
    {
        Register<AttackFrostTombAction>("attack frost tomb");
        Register<AttackDalronnAction>("attack dalronn");
        Register<SetBehindTargetAction>("ingvar get behind");
        Register<IngvarDodgeSmashAction>("ingvar dodge smash");
        Register<IngvarSmashReturnAction>("ingvar smash return");
    }
};

#endif
