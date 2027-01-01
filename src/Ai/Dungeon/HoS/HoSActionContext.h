/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HOSACTIONCONTEXT_H
#define PLAYERBOTS_HOSACTIONCONTEXT_H

#include "HoSActions.h"
#include "NamedObjectContext.h"

class WotlkDungeonHoSActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonHoSActionContext()
    {
        Register<ShatterSpreadAction>("shatter spread");
        Register<AvoidLightningRingAction>("avoid lightning ring");
    }
};

#endif
