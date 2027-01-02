/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OffensivePotionTrigger.h"
#include "Creature.h"
#include "Playerbots.h"

bool OffensivePotionTrigger::IsActive()
{
    // HasCooldown does not show a potion that the bot drank in this fight, but GetLastPotionId does.
    if (!bot->IsInCombat() || bot->GetLastPotionId())
        return false;

    // A bot cannot use an item during a cast. Without the reset, each check can come during a different cast.
    if (bot->IsNonMeleeSpellCast(false, false, true))
    {
        lastCheckTime = 0;
        return false;
    }

    // The core ignores item use, without an error, while the bot controls a vehicle.
    if (bot->m_mover != bot)
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    Creature* creature = target ? target->ToCreature() : nullptr;
    return creature && (creature->IsDungeonBoss() || creature->isWorldBoss());
}
