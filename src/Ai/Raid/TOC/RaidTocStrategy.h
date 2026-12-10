
#ifndef PLAYERBOTS_RAIDTOCSTRATEGY_H
#define PLAYERBOTS_RAIDTOCSTRATEGY_H

#include "Strategy.h"

class RaidTocStrategy : public Strategy
{
public:
    RaidTocStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}
    std::string const getName() override { return "toc"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};

#endif
