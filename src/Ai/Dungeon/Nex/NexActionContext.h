/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NEXACTIONCONTEXT_H
#define PLAYERBOTS_NEXACTIONCONTEXT_H

#include "NamedObjectContext.h"
#include "NexActions.h"

class WotlkDungeonNexActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonNexActionContext()
    {
        Register<MoveFromWhirlwindAction>("move from whirlwind");
        Register<FirebombSpreadAction>("firebomb spread");
        Register<TelestraSplitTargetAction>("telestra split target");
        Register<ChaoticRiftTargetAction>("chaotic rift target");
        Register<DodgeSpikesAction>("dodge spikes");
        Register<IntenseColdJumpAction>("intense cold jump");
    }
};

#endif
