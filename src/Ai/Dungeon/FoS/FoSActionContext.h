/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_FOSACTIONCONTEXT_H
#define PLAYERBOTS_FOSACTIONCONTEXT_H

#include "FoSActions.h"
#include "NamedObjectContext.h"

class WotlkDungeonFoSActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonFoSActionContext()
    {
        Register<MoveFromBronjahmAction>("move from bronjahm");
        Register<AttackCorruptedSoulFragmentAction>("attack corrupted soul fragment");
        Register<BronjahmGroupPositionAction>("bronjahm group position");
        Register<DevourerOfSoulsAction>("devourer of souls");
    }
};

#endif
