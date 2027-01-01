/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ONYTRIGGERCONTEXT_H
#define PLAYERBOTS_ONYTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "OnyTriggers.h"

class RaidOnyxiaTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidOnyxiaTriggerContext()
    {
        Register<OnyxiaNearTailTrigger>("ony near tail");
        Register<OnyxiaDeepBreathTrigger>("ony deep breath warning");
        Register<RaidOnyxiaFireballSplashTrigger>("ony fireball splash incoming");
        Register<RaidOnyxiaWhelpsSpawnTrigger>("ony whelps spawn");
        Register<OnyxiaAvoidEggsTrigger>("ony avoid eggs");
        Register<OnyxiaPhaseThreeThreatHoldTrigger>("ony phase three threat hold");
        Register<OnyxiaNoEncounterInProgressTrigger>("ony no encounter in progress");
    }
};

#endif
