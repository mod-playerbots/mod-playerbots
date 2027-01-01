/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_OCTRIGGERCONTEXT_H
#define PLAYERBOTS_OCTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "OCTriggers.h"

class WotlkDungeonOccTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonOccTriggerContext()
    {
        Register<DrakosUnstableSphereTrigger>("unstable sphere");
        Register<DrakeMountTrigger>("drake mount");
        Register<DrakeDismountTrigger>("drake dismount");
        Register<GroupFlyingTrigger>("group flying");
        Register<DrakeCombatTrigger>("drake combat");
        Register<VarosCloudstriderTrigger>("varos cloudstrider");
        Register<UromArcaneExplosionTrigger>("arcane explosion");
        Register<UromTimeBombTrigger>("time bomb");
    }
};

#endif
