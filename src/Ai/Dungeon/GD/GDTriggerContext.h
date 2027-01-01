/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_GDTRIGGERCONTEXT_H
#define PLAYERBOTS_GDTRIGGERCONTEXT_H

#include "GDTriggers.h"
#include "NamedObjectContext.h"

class WotlkDungeonGDTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonGDTriggerContext()
    {
        Register<SladranPoisonNovaTrigger>("poison nova");
        Register<SladranSnakeWrapTrigger>("snake wrap");
        Register<SladranStackOnTankTrigger>("slad'ran stack on tank");
        Register<SladranTankHoldTrigger>("slad'ran tank hold");
        Register<GaldarahWhirlingSlashTrigger>("whirling slash");
    }
};

#endif
