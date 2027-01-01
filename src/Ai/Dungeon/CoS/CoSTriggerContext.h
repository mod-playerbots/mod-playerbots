/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_COSTRIGGERCONTEXT_H
#define PLAYERBOTS_COSTRIGGERCONTEXT_H

#include "CoSTriggers.h"
#include "NamedObjectContext.h"

class WotlkDungeonCoSTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonCoSTriggerContext()
    {
        Register<ExplodeGhoulTrigger>("explode ghoul");
        Register<EpochRangedTrigger>("epoch ranged");
    }
};

#endif
