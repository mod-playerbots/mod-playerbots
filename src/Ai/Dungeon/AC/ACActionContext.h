/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ACACTIONCONTEXT_H
#define PLAYERBOTS_ACACTIONCONTEXT_H

#include "ACActions.h"
#include "NamedObjectContext.h"

class TbcDungeonAuchenaiCryptsActionContext : public NamedObjectContext<Action>
{
public:
    TbcDungeonAuchenaiCryptsActionContext()
    {
        Register<ShirrakTankPositionBossAction>("shirrak tank position boss");
        Register<ShirrakFleeFocusFireAction>("shirrak flee focus fire");
        Register<ShirrakRangedKeepDistanceAction>("shirrak ranged keep distance");
    }
};

#endif
