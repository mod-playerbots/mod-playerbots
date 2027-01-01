/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HOLTRIGGERCONTEXT_H
#define PLAYERBOTS_HOLTRIGGERCONTEXT_H

#include "HoLTriggers.h"
#include "NamedObjectContext.h"

class WotlkDungeonHoLTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonHoLTriggerContext()
    {
        Register<StormforgedLieutenantTrigger>("stormforged lieutenant");
        Register<BjarngrimWhirlwindTrigger>("whirlwind");
        Register<VolkhanTrigger>("volkhan");
        Register<IonarStaticOverloadTrigger>("static overload");
        Register<IonarBallLightningTrigger>("ball lightning");
        Register<IonarTankAggroTrigger>("ionar tank aggro");
        Register<IonarDisperseTrigger>("ionar disperse");
        Register<LokenRangedTrigger>("loken ranged");
        Register<LokenLightningNovaTrigger>("lightning nova");
    }
};

#endif
