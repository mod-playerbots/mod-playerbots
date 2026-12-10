/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_HORSTRATEGY_H
#define PLAYERBOTS_HORSTRATEGY_H

#include "Strategy.h"

class WotlkDungeonHoRStrategy : public Strategy
{
public:
    explicit WotlkDungeonHoRStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}
    const std::string getName() override { return "wotlk-hor"; } // NOSONAR
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};

#endif
