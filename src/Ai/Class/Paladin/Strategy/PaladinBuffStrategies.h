/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_PALADINBUFFSTRATEGIES_H
#define PLAYERBOTS_PALADINBUFFSTRATEGIES_H

#include "PaladinBlessingTypes.h"
#include "Strategy.h"
#include <string>
#include <utility>
#include <vector>

class PlayerbotAI;

namespace ai::blessing
{
    struct PaladinBlessingClassStrategyDescriptor
    {
        uint8       classId;
        char const* suffix;
    };

    // Names are shared by the strategy factories and the blessing planner. The master choices
    // are sibling strategies; each class receives its own sibling group of these same choices.
    char const* BlessingAssignmentStrategyName(BlessingAssignmentMode mode);
    std::vector<PaladinBlessingClassStrategyDescriptor> const& PaladinBlessingClassStrategies();
    BlessingStrategyPreferences GetPaladinBlessingStrategyPreferences(PlayerbotAI* botAI);
}

// Marker strategy for a blessing policy: a master policy or a class-qualified override.
// It carries no triggers; its presence is the policy the blessing planner reads.
class PaladinBlessingPolicyStrategy : public Strategy
{
public:
    PaladinBlessingPolicyStrategy(PlayerbotAI* botAI, std::string strategyName)
        : Strategy(botAI), _strategyName(std::move(strategyName)) {}

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    std::string const getName() override { return _strategyName; }

private:
    std::string _strategyName;
};

class PaladinBuffArmorStrategy : public Strategy
{
public:
    PaladinBuffArmorStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    std::string const getName() override { return "barmor"; }
};

class PaladinBuffAoeStrategy : public Strategy
{
public:
    PaladinBuffAoeStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    std::string const getName() override { return "baoe"; }
};

class PaladinBuffCastStrategy : public Strategy
{
public:
    PaladinBuffCastStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    std::string const getName() override { return "bcast"; }
};

class PaladinBuffSpeedStrategy : public Strategy
{
public:
    PaladinBuffSpeedStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    std::string const getName() override { return "bspeed"; }
};

class PaladinBuffThreatStrategy : public Strategy
{
public:
    PaladinBuffThreatStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    std::string const getName() override { return "bthreat"; }
};

class PaladinShadowResistanceStrategy : public Strategy
{
public:
    PaladinShadowResistanceStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    std::string const getName() override { return "rshadow"; }
};

class PaladinFrostResistanceStrategy : public Strategy
{
public:
    PaladinFrostResistanceStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    std::string const getName() override { return "rfrost"; }
};

class PaladinFireResistanceStrategy : public Strategy
{
public:
    PaladinFireResistanceStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    std::string const getName() override { return "rfire"; }
};

#endif
