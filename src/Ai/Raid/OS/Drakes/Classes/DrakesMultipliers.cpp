/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesMultipliers.h"

#include "Action.h"
#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidEncounter.h"

using namespace OsDrakes;

namespace Family = RaidEncounterRules::Family;

float DrakeTankLockMultiplier::GetValue(Action* action)
{
    Unit* target = action->GetTarget();
    if (!target)
        return 1.0f;

    bool const onDrake = target->GetEntry() == DrakeEntry(_drake);
    if (PlayerbotAI::IsMainTank(bot))
        return onDrake ? 1.0f : 0.0f;

    if (PlayerbotAI::IsAssistTank(bot) && onDrake && (ClassifyAction(bot, action) & Family::Taunt))
        return 0.0f;

    return 1.0f;
}
