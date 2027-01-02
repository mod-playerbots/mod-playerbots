/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_VHTRIGGERCONTEXT_H
#define PLAYERBOTS_VHTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "VHTriggers.h"

class WotlkDungeonVHTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonVHTriggerContext()
    {
        Register<ErekemTargetTrigger>("erekem target");
        Register<IchoronTargetTrigger>("ichoron target");
        Register<VoidShiftTrigger>("void shift");
        Register<ShroudOfDarknessTrigger>("shroud of darkness");
        Register<CyanigosaPositioningTrigger>("cyanigosa positioning");
    }
};

#endif
