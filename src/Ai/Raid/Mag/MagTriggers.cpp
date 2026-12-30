/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MagTriggers.h"
#include "EncounterHelpers.h"
#include "MagHelpers.h"
#include "Playerbots.h"

using namespace MagHelpers;
using namespace EncounterHelpers;

bool MagtheridonNoEncounterInProgressTrigger::IsActive()
{
    return !IsEncounterInProgress(bot, MAP_MAGTHERIDONS_LAIR) &&
        IsMechanicTrackerBot(bot, MAP_MAGTHERIDONS_LAIR);
}

bool MagtheridonMainTankShouldTankChannelersTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsMainTank(bot))
        return false;

    Unit* magtheridon = GetMagtheridon(bot);
    return magtheridon && !IsMagtheridonActive(magtheridon);
}

bool MagtheridonAssistTanksShouldTankChannelersTrigger::IsActiveInEncounter()
{
    if (GetChanneler(bot, NORTHWEST_CHANNELER_DB_GUID) &&
        PlayerbotAI::IsAssistTankOfIndex(bot, 0, true))
    {
        return true;
    }

    return GetChanneler(bot, NORTHEAST_CHANNELER_DB_GUID) &&
        PlayerbotAI::IsAssistTankOfIndex(bot, 1, true);
}

bool MagtheridonHunterShouldMisdirectChannelersTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    return GetChanneler(bot, WEST_CHANNELER_DB_GUID) || GetChanneler(bot, EAST_CHANNELER_DB_GUID);
}

bool MagtheridonShouldFocusAttacksOnChannelersTrigger::IsActiveInEncounter()
{
    if (!IsAnyChannelerAlive(bot))
        return false;

    // A tank runs this action only to mark the Channelers, and only if it is the mechanic tracker.
    // Tanks have their own actions for attacking the Channelers.
    return !PlayerbotAI::IsTank(bot) || IsMechanicTrackerBot(bot, MAP_MAGTHERIDONS_LAIR);
}

bool MagtheridonDpsHoldIsActiveTrigger::IsActiveInEncounter()
{
    Unit* magtheridon = GetMagtheridon(bot);
    return magtheridon && IsMagtheridonDpsHoldActive(bot, magtheridon) &&
        !IsAnyChannelerAlive(bot);
}

bool MagtheridonBurningAbyssalSpawnedTrigger::IsActiveInEncounter()
{
    return bot->getClass() == CLASS_WARLOCK && !GetBurningAbyssals(bot).empty();
}

bool MagtheridonPetShouldSwitchTargetTrigger::IsActiveInEncounter()
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet || !pet->IsAlive() || pet->HasReactState(REACT_PASSIVE))
        return false;

    Unit* target = GetMagtheridonPetTarget(botAI, pet);
    return target && pet->GetVictim() != target;
}

bool MagtheridonShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* magtheridon = GetMagtheridon(bot);
    if (!magtheridon || !IsMagtheridonActive(magtheridon))
        return false;

    // This includes an assist tank that pulls aggro.
    return magtheridon->GetVictim() == bot || PlayerbotAI::IsMainTank(bot);
}

bool MagtheridonRangedShouldSpreadTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* magtheridon = GetMagtheridon(bot);
    if (!magtheridon || !IsMagtheridonActive(magtheridon) || magtheridon->GetVictim() == bot)
        return false;

    if (!IsCubeClicker(bot))
        return true;

    return !IsBlastNovaInterimOver(magtheridon->GetInstanceId());
}

bool MagtheridonStandingInDebrisTrigger::IsActiveInEncounter()
{
    return IsCeilingCollapsed(bot) &&
        IsPositionInActiveDebris(botAI, bot->GetPositionX(), bot->GetPositionY());
}

bool MagtheridonIncomingBlastNovaTrigger::IsActiveInEncounter()
{
    if (!IsCubeClicker(bot))
        return false;

    Unit* magtheridon = GetMagtheridon(bot);
    return magtheridon && IsMagtheridonActive(magtheridon);
}

bool MagtheridonShouldManageTimersAndAssignmentsTrigger::IsActiveInEncounter()
{
    if (!IsMechanicTrackerBot(bot, MAP_MAGTHERIDONS_LAIR))
        return false;

    Unit* magtheridon = GetMagtheridon(bot);
    return magtheridon && IsMagtheridonActive(magtheridon);
}
