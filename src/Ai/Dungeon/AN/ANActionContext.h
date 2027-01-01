/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ANACTIONCONTEXT_H
#define PLAYERBOTS_ANACTIONCONTEXT_H

#include "ANActions.h"
#include "NamedObjectContext.h"

class WotlkDungeonANActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonANActionContext()
    {
        Register<AttackWebWrapAction>("attack web wrap");
        Register<WatchersTargetAction>("krik'thir priority");
        Register<AnubarakDodgePoundAction>("dodge pound");
    }
};

#endif
