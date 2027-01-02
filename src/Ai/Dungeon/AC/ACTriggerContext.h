/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ACTRIGGERCONTEXT_H
#define PLAYERBOTS_ACTRIGGERCONTEXT_H

#include "ACTriggers.h"
#include "NamedObjectContext.h"

class TbcDungeonAuchenaiCryptsTriggerContext : public NamedObjectContext<Trigger>
{
public:
    // Shirrak the Dead Watcher
    TbcDungeonAuchenaiCryptsTriggerContext()
    {
        Register<ShirrakTankPositionBossTrigger>("shirrak tank position boss");
        Register<ShirrakFleeFocusFireTrigger>("shirrak flee focus fire");
        Register<ShirrakRangedKeepDistanceTrigger>("shirrak ranged keep distance");
    }
};

#endif
