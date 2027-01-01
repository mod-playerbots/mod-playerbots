/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_FOSTRIGGERCONTEXT_H
#define PLAYERBOTS_FOSTRIGGERCONTEXT_H

#include "FoSTriggers.h"
#include "NamedObjectContext.h"

class WotlkDungeonFoSTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonFoSTriggerContext()
    {
        Register<BronjahmPositionTrigger>("bronjahm position");
        Register<MoveFromBronjahmTrigger>("move from bronjahm");
        Register<SwitchToSoulFragment>("switch to soul fragment");
        Register<DevourerOfSoulsTrigger>("devourer of souls");
    }
};

#endif
