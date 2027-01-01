/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_NEXTRIGGERCONTEXT_H
#define PLAYERBOTS_NEXTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "NexTriggers.h"

class WotlkDungeonNexTriggerContext : public NamedObjectContext<Trigger>
{
public:
    WotlkDungeonNexTriggerContext()
    {
        Register<FactionCommanderWhirlwindTrigger>("faction commander whirlwind");
        Register<TelestraFirebombTrigger>("telestra firebomb");
        Register<TelestraSplitPhaseTrigger>("telestra split phase");
        Register<ChaoticRiftTrigger>("chaotic rift");
        Register<OrmorokSpikesTrigger>("ormorok spikes");
        Register<OrmorokStackTrigger>("ormorok stack");
        Register<IntenseColdTrigger>("intense cold");
        Register<KeristraszaPositioningTrigger>("keristrasza positioning");
    }
};

#endif
