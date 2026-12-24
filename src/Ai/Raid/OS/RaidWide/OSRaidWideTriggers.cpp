/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSRaidWideTriggers.h"

#include "OSShared.h"
#include "Player.h"

bool OsOpenerSwingTrigger::IsActive()
{
    return !ObsidianSanctum::HasTwilightShift(bot) && !ObsidianSanctum::OsOpenerBosses(botAI).empty() &&
           RaidOpenerSwingTrigger::IsActive();
}

bool OsOpenerRedirectTrigger::IsActive()
{
    return !ObsidianSanctum::HasTwilightShift(bot) && RaidOpenerRedirectTrigger::IsActive();
}
