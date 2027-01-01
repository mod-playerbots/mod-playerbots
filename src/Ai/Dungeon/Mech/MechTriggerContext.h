/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MECHTRIGGERCONTEXT_H
#define PLAYERBOTS_MECHTRIGGERCONTEXT_H

#include "MechTriggers.h"
#include "NamedObjectContext.h"

class TbcDungeonMechanarTriggerContext : public NamedObjectContext<Trigger>
{
public:
    TbcDungeonMechanarTriggerContext()
    {
        Register<SepethreaKiteFlameTrigger>("sepethrea kite flame");
        Register<SepethreaAvoidFlameTrigger>("sepethrea avoid flame");
        Register<SepethreaTrailTrigger>("sepethrea trail");
        Register<SepethreaFocusBossTrigger>("sepethrea focus boss");
    }
};

#endif
