/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_POSTRIGGERCONTEXT_H
#define PLAYERBOTS_POSTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "PoSTriggers.h"

class WotlkDungeonPoSTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonPoSTriggerContext()
    {
        Register<IckAndKrickTrigger>("ick and krick");
        Register<TyrannusTrigger>("tyrannus");
    }
};

#endif
