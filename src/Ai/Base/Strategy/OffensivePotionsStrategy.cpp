/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OffensivePotionsStrategy.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "UseItemAction.h"

float SaveOffensivePotionMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<UseManaPotion*>(action) ||
        AI_VALUE2(uint8, "mana", "self target") < sPlayerbotAIConfig.LowMana)
        return 1.0f;

    Action* offensivePotion = context->GetAction("offensive potion");
    return offensivePotion && offensivePotion->isUseful() && offensivePotion->isPossible() ? 0.0f : 1.0f;
}

bool OffensivePotionsStrategy::IsEnabledFor(Player* bot)
{
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI || !botAI->HasStrategy("offensive potions", BOT_STATE_COMBAT))
        return false;

    // IsDps() stays true for a DPS bot switched to tank or healer, because its non-combat "dps assist" counts as DPS.
    return PlayerbotAI::IsDps(bot) && !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot);
}

void OffensivePotionsStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    UsePotionsStrategy::InitTriggers(triggers);

    triggers.push_back(new TriggerNode("offensive potion", { NextAction("offensive potion", ACTION_HIGH) }));
}

void OffensivePotionsStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new SaveOffensivePotionMultiplier(botAI));
}
