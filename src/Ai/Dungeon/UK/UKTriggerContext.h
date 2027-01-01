/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_UKTRIGGERCONTEXT_H
#define PLAYERBOTS_UKTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "UKTriggers.h"

class WotlkDungeonUKTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonUKTriggerContext()
    {
        Register<KelesethFrostTombTrigger>("keleseth frost tomb");
        Register<DalronnDpsTrigger>("dalronn priority");
        Register<IngvarDreadfulRoarTrigger>("ingvar dreadful roar");
        Register<IngvarSmashTankTrigger>("ingvar smash tank");
        Register<IngvarSmashTankReturnTrigger>("ingvar smash tank return");
        Register<NotBehindIngvarTrigger>("not behind ingvar");
    }
};

#endif
