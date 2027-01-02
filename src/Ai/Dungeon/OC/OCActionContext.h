/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_OCACTIONCONTEXT_H
#define PLAYERBOTS_OCACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "OCActions.h"

class WotlkDungeonOccActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonOccActionContext()
    {
        Register<AvoidUnstableSphereAction>("avoid unstable sphere");
        Register<MountDrakeAction>("mount drake");
        Register<DismountDrakeAction>("dismount drake");
        Register<OccFlyDrakeAction>("occ fly drake");
        Register<OccDrakeAttackAction>("occ drake attack");
        Register<AvoidArcaneExplosionAction>("avoid arcane explosion");
        Register<TimeBombSpreadAction>("time bomb spread");
    }
};

#endif
