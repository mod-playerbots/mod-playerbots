/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAMPTRIGGERCONTEXT_H
#define PLAYERBOTS_RAMPTRIGGERCONTEXT_H

#include "NamedObjectContext.h"
#include "RampTriggers.h"

class TbcDungeonHellfireRampartsTriggerContext : public NamedObjectContext<Trigger>
{
public:
    TbcDungeonHellfireRampartsTriggerContext()
    {
        // Watchkeeper Gargolmar
        Register<GargolmarHellfireWatchersAreActiveTrigger>(
            "gargolmar hellfire watchers are active");

        // Omor the Unscarred
        Register<OmorTreacheryAuraTrigger>("omor treachery aura");
        Register<OmorTankHasTreacheryAuraTrigger>("omor tank has treachery aura");
        Register<OmorRangedSpreadTrigger>("omor ranged spread");
        Register<OmorFiendishHoundIsActiveTrigger>("omor fiendish hound is active");

        // Vazruden & Nazan
        Register<VazrudenTankPositionBossTrigger>("vazruden tank position boss");
        Register<VazrudenBossIsActiveTrigger>("vazruden boss is active");
        Register<NazanBossTremorTotemTrigger>("nazan boss tremor totem");
        Register<NazanBossFireResistanceTotemTrigger>("nazan boss fire resistance totem");
        Register<NazanBossFireResistanceAuraTrigger>("nazan boss fire resistance aura");
    }
};

#endif
