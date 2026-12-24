/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RitualOfSoulsStrategy.h"

#include "FollowActions.h"
#include "FoodActions.h"
#include "LastMovementValue.h"
#include "Playerbots.h"
#include "RitualOfSoulsValues.h"

float RitualOfSoulsMultiplier::GetValue(Action* action)
{
    if (IsChannelingRitualOfSouls(bot))
        return dynamic_cast<DrinkAction*>(action) || dynamic_cast<EatAction*>(action) ? 0.0f : 1.0f;

    // The "melee" and "queue" formations follow a unit directly and ignore a movement hold
    if (dynamic_cast<FollowAction*>(action) && AI_VALUE(LastMovement&, "last movement").IsHoldActive() &&
        (AI_VALUE(ObjectGuid, "ritual of souls portal") || AI_VALUE(ObjectGuid, "ritual of souls soulwell")))
        return 0.0f;

    return 1.0f;
}

void RitualOfSoulsStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(
        new TriggerNode("ritual of souls portal nearby", { NextAction("join ritual of souls", ACTION_HIGH + 7) }));
    triggers.push_back(new TriggerNode("soulwell nearby", { NextAction("use soulwell", ACTION_HIGH + 6) }));
}

void RitualOfSoulsStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new RitualOfSoulsMultiplier(botAI));
}
