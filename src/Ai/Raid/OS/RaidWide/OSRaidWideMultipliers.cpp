/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSRaidWideMultipliers.h"

#include "OSShared.h"
#include "Player.h"

float OsOpenerHoldMultiplier::GetValue(Action* action)
{
    return ObsidianSanctum::HasTwilightShift(bot) ? 1.0f : RaidOpenerHoldMultiplier::GetValue(action);
}
