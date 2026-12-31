/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_OFFENSIVEPOTIONSSTRATEGY_H
#define PLAYERBOTS_OFFENSIVEPOTIONSSTRATEGY_H

#include "UsePotionsStrategy.h"

class Player;
class PlayerbotAI;

// The game permits one potion per fight, so the bot keeps it for damage until its mana is low.
class SaveOffensivePotionMultiplier : public Multiplier
{
public:
    SaveOffensivePotionMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "save offensive potion") {}

    float GetValue(Action* action) override;
};

class OffensivePotionsStrategy : public UsePotionsStrategy
{
public:
    OffensivePotionsStrategy(PlayerbotAI* botAI) : UsePotionsStrategy(botAI) {}

    static bool IsEnabledFor(Player* bot);

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
    std::string const getName() override { return "offensive potions"; }
};

#endif
