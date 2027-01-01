/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_VOATRIGGERCONTEXT_H
#define PLAYERBOTS_VOATRIGGERCONTEXT_H

#include "BossAuraTriggers.h"
#include "NamedObjectContext.h"
#include "VoATriggers.h"

class RaidVoATriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidVoATriggerContext()
    {
        Register<EmalonMarkBossTrigger>("emalon mark boss trigger");
        Register<EmalonLightingNovaTrigger>("emalon lighting nova trigger");
        Register<EmalonOverchargeTrigger>("emalon overcharge trigger");
        Register<EmalonFallFromFloorTrigger>("emalon fall from floor trigger");
        Register<BossNatureResistanceTrigger>(
            "emalon nature resistance trigger", "emalon the storm watcher");
        Register<BossFireResistanceTrigger>(
            "koralon fire resistance trigger", "koralon the flame watcher");
    }
};

#endif
