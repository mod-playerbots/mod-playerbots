/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LockpickTriggers.h"

#include "LockpickAction.h"
#include "LockpickTargetValue.h"
#include "Playerbots.h"

bool LockpickTargetTrigger::IsActive()
{
    LockpickTarget& target = AI_VALUE(LockpickTarget&, "lockpick target");
    if (!target.Guid)
        return false;

    uint32 requiredSkill = 0;
    GameObject* go = botAI->GetGameObject(target.Guid);
    if (botAI->GetState() == BOT_STATE_NON_COMBAT && bot->IsAlive() && !bot->IsInCombat() &&
        time(nullptr) <= target.Until && IsClosedPickLock(go, bot, requiredSkill) &&
        bot->IsWithinDistInMap(go, LOCKPICK_DROP_RANGE))
        return true;

    DropLockpickTarget(bot, target);
    return false;
}
