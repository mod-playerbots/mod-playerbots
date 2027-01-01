/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AKTRIGGERCONTEXT_H
#define PLAYERBOTS_AKTRIGGERCONTEXT_H

#include "AKTriggers.h"
#include "NamedObjectContext.h"

class WotlkDungeonOKTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonOKTriggerContext()
    {
        Register<NadoxGuardianTrigger>("nadox guardian");
        Register<JedogaVolunteerTrigger>("jedoga volunteer");
        Register<ShadowCrashTrigger>("shadow crash");
    }
};

#endif
