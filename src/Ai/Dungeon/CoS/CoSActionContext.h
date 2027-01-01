/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_COSACTIONCONTEXT_H
#define PLAYERBOTS_COSACTIONCONTEXT_H

#include "CoSActions.h"
#include "NamedObjectContext.h"

class WotlkDungeonCoSActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonCoSActionContext()
    {
        Register<ExplodeGhoulSpreadAction>("explode ghoul spread");
        Register<EpochStackAction>("epoch stack");
    }
};

#endif
