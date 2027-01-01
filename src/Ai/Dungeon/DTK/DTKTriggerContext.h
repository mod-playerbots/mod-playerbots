/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_DTKTRIGGERCONTEXT_H
#define PLAYERBOTS_DTKTRIGGERCONTEXT_H

#include "DTKTriggers.h"
#include "GenericTriggers.h"
#include "NamedObjectContext.h"

class WotlkDungeonDTKTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonDTKTriggerContext()
    {
        Register<CorpseExplodeTrigger>("corpse explode");
        Register<ArcaneFieldTrigger>("arcane field");
        Register<GiftOfTharonjaTrigger>("gift of tharon'ja");
        Register<TwoTriggers>("tharon'ja out of melee", "gift of tharon'ja", "enemy out of melee");
    }
};

#endif
