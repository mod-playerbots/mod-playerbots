/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HOLACTIONCONTEXT_H
#define PLAYERBOTS_HOLACTIONCONTEXT_H

#include "HoLActions.h"
#include "NamedObjectContext.h"

class WotlkDungeonHoLActionContext : public NamedObjectContext<Action>
{
public:
    WotlkDungeonHoLActionContext()
    {
        Register<BjarngrimTargetAction>("bjarngrim target");
        Register<AvoidWhirlwindAction>("avoid whirlwind");
        Register<VolkhanTargetAction>("volkhan target");
        Register<StaticOverloadSpreadAction>("static overload spread");
        Register<BallLightningSpreadAction>("ball lightning spread");
        Register<IonarTankPositionAction>("ionar tank position");
        Register<DispersePositionAction>("disperse position");
        Register<LokenStackAction>("loken stack");
        Register<AvoidLightningNovaAction>("avoid lightning nova");
    }
};

#endif
