/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MAGTRIGGERCONTEXT_H
#define PLAYERBOTS_MAGTRIGGERCONTEXT_H

#include "MagTriggers.h"
#include "NamedObjectContext.h"

class RaidMagtheridonTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidMagtheridonTriggerContext() : NamedObjectContext<Trigger>()
    {
        Register<MagtheridonNoEncounterInProgressTrigger>("magtheridon no encounter in progress");
        Register<MagtheridonMainTankShouldTankChannelersTrigger>(
            "magtheridon main tank should tank channelers");
        Register<MagtheridonAssistTanksShouldTankChannelersTrigger>(
            "magtheridon assist tanks should tank channelers");
        Register<MagtheridonHunterShouldMisdirectChannelersTrigger>(
            "magtheridon hunter should misdirect channelers");
        Register<MagtheridonShouldFocusAttacksOnChannelersTrigger>(
            "magtheridon should focus attacks on channelers");
        Register<MagtheridonDpsHoldIsActiveTrigger>("magtheridon dps hold is active");
        Register<MagtheridonBurningAbyssalSpawnedTrigger>("magtheridon burning abyssal spawned");
        Register<MagtheridonPetShouldSwitchTargetTrigger>("magtheridon pet should switch target");
        Register<MagtheridonShouldBeTankedTrigger>("magtheridon should be tanked");
        Register<MagtheridonRangedShouldSpreadTrigger>("magtheridon ranged should spread");
        Register<MagtheridonStandingInDebrisTrigger>("magtheridon standing in debris");
        Register<MagtheridonIncomingBlastNovaTrigger>("magtheridon incoming blast nova");
        Register<MagtheridonShouldManageTimersAndAssignmentsTrigger>(
            "magtheridon should manage timers and assignments");
    }
};

#endif
