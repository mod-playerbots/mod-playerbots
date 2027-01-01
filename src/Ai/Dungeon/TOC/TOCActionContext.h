/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCACTIONCONTEXT_H
#define PLAYERBOTS_TOCACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "TOCActions.h"

class WotlkDungeonToCActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonToCActionContext()
    {
        Register<ToCLanceAction>("toc lance");
        Register<ToCUELanceAction>("toc ue lance");
        Register<ToCMountAction>("toc mount");
        Register<ToCMountedAction>("toc mounted");
        Register<ToCEadricAction>("toc eadric");
    }
};

#endif
