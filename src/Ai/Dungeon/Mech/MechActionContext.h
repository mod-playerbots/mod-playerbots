/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MECHACTIONCONTEXT_H
#define PLAYERBOTS_MECHACTIONCONTEXT_H

#include "MechActions.h"
#include "NamedObjectContext.h"

class TbcDungeonMechanarActionContext : public NamedObjectContext<Action>
{
public:
    TbcDungeonMechanarActionContext()
    {
        Register<SepethreaKiteFlameAction>("sepethrea kite flame");
        Register<SepethreaAvoidFlameAction>("sepethrea avoid flame");
        Register<SepethreaAvoidTrailAction>("sepethrea avoid trail");
        Register<SepethreaFocusBossAction>("sepethrea focus boss");
    }
};

#endif
