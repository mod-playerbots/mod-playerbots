/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_UPTRIGGERCONTEXT_H
#define PLAYERBOTS_UPTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "UPTriggers.h"

class WotlkDungeonUPTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonUPTriggerContext()
    {
        Register<SkadiFreezingCloudTrigger>("freezing cloud");
        Register<SkadiWhirlwindTrigger>("skadi whirlwind");
        Register<YmironBaneTrigger>("ymiron bane");
    }
};

#endif
