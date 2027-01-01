/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTRIGGERCONTEXT_H
#define PLAYERBOTS_TOCTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "TOCTriggers.h"

class WotlkDungeonToCTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonToCTriggerContext()
    {
        Register<ToCLanceTrigger>("toc lance");
        Register<ToCUELanceTrigger>("toc ue lance");
        Register<ToCMountNearTrigger>("toc mount near");
        Register<ToCMountedTrigger>("toc mounted");
        Register<ToCEadricTrigger>("toc eadric");
    }
};

#endif
