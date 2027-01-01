/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_VHACTIONCONTEXT_H
#define PLAYERBOTS_VHACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "VHActions.h"

class WotlkDungeonVHActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonVHActionContext()
    {
        Register<AttackErekemAction>("attack erekem");
        Register<AttackIchorGlobuleAction>("attack ichor globule");
        Register<AttackVoidSentryAction>("attack void sentry");
    }
};

#endif
