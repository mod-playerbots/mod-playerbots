/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_OSACTIONCONTEXT_H
#define PLAYERBOTS_OSACTIONCONTEXT_H

#include "Action.h"
#include "NamedObjectContext.h"
#include "OSActions.h"

class RaidOsActionContext : public NamedObjectContext<Action>
{
public:
    RaidOsActionContext()
    {
        Register<SartharionTankPositionAction>("sartharion tank position");
        Register<AvoidTwilightFissureAction>("avoid twilight fissure");
        Register<AvoidFlameTsunamiAction>("avoid flame tsunami");
        Register<SartharionAttackPriorityAction>("sartharion attack priority");
        Register<EnterTwilightPortalAction>("enter twilight portal");
        Register<ExitTwilightPortalAction>("exit twilight portal");
    }
};

#endif
