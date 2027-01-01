/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_OSTRIGGERCONTEXT_H
#define PLAYERBOTS_OSTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "OSTriggers.h"

class RaidOsTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidOsTriggerContext()
    {
        Register<SartharionTankTrigger>("sartharion tank");
        Register<FlameTsunamiTrigger>("flame tsunami");
        Register<TwilightFissureTrigger>("twilight fissure");
        Register<SartharionDpsTrigger>("sartharion dps");
        Register<SartharionMeleePositioningTrigger>("sartharion melee positioning");
        Register<TwilightPortalEnterTrigger>("twilight portal enter");
        Register<TwilightPortalExitTrigger>("twilight portal exit");
    }
};

#endif
