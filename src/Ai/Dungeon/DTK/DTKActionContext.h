/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_DTKACTIONCONTEXT_H
#define PLAYERBOTS_DTKACTIONCONTEXT_H

#include "Action.h"
#include "DTKActions.h"
#include "NamedObjectContext.h"

class WotlkDungeonDTKActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonDTKActionContext()
    {
        Register<CorpseExplodeSpreadAction>("corpse explode spread");
        Register<AvoidArcaneFieldAction>("avoid arcane field");
        Register<NovosDefaultPositionAction>("novos positioning");
        Register<NovosTargetPriorityAction>("novos target priority");
        Register<CastSlayingStrikeAction>("slaying strike");
        Register<CastTharonjaTauntAction>("tharonja taunt");
        Register<CastBoneArmorAction>("bone armor");
        Register<CastTouchOfLifeAction>("touch of life");
    }
};

#endif
