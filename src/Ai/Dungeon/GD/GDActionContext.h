/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GDACTIONCONTEXT_H
#define PLAYERBOTS_GDACTIONCONTEXT_H

#include "GDActions.h"
#include "NamedObjectContext.h"

class WotlkDungeonGDActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonGDActionContext()
    {
        Register<AvoidPoisonNovaAction>("avoid poison nova");
        Register<AttackSnakeWrapAction>("attack snake wrap");
        Register<SladranStackOnTankAction>("slad'ran stack on tank");
        Register<SladranTankHoldAction>("slad'ran tank hold");
        Register<AvoidWhirlingSlashAction>("avoid whirling slash");
    }
};

#endif
