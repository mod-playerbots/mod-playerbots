/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_UBTRIGGERCONTEXT_H
#define PLAYERBOTS_UBTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "UBTriggers.h"

class TbcDungeonUnderbogTriggerContext : public NamedObjectContext<Trigger>
{
public:
    TbcDungeonUnderbogTriggerContext()
    {
        Register<UBFoulSporesTrigger>("ub foul spores");
        Register<UBSporeCloudDangerTrigger>("ub spore cloud danger");
        Register<UBUnderbatLashTrigger>("ub underbat lash");
    }
};

#endif
