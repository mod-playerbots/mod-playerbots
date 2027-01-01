/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_UBACTIONCONTEXT_H
#define PLAYERBOTS_UBACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "UBActions.h"

class TbcDungeonUnderbogActionContext : public NamedObjectContext<Action>
{
public:
    TbcDungeonUnderbogActionContext()
    {
        Register<UBRetreatFromFoulSporesAction>("ub retreat from foul spores");
        Register<UBVacateSporeCloudAction>("ub vacate spore cloud");
        Register<UBClearUnderbatBackAction>("ub clear underbat back");
    }
};

#endif
