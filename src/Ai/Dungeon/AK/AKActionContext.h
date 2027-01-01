/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_AKACTIONCONTEXT_H
#define PLAYERBOTS_AKACTIONCONTEXT_H

#include "AKActions.h"
#include "NamedObjectContext.h"

class WotlkDungeonOKActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonOKActionContext()
    {
        Register<AttackNadoxGuardianAction>("attack nadox guardian");
        Register<AttackJedogaVolunteerAction>("attack jedoga volunteer");
        Register<AvoidShadowCrashAction>("avoid shadow crash");
    }
};

#endif
