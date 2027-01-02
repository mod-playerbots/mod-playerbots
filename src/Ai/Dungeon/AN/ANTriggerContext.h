/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ANTRIGGERCONTEXT_H
#define PLAYERBOTS_ANTRIGGERCONTEXT_H

#include "ANTriggers.h"
#include "NamedObjectContext.h"

class WotlkDungeonANTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonANTriggerContext()
    {
        Register<KrikthirWebWrapTrigger>("krik'thir web wrap");
        Register<KrikthirWatchersTrigger>("krik'thir watchers");
        Register<AnubarakPoundTrigger>("anub'arak pound");
    }
};

#endif
