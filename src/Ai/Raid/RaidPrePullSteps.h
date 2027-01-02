/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDPREPULLSTEPS_H
#define PLAYERBOTS_RAIDPREPULLSTEPS_H

#include "Action.h"
#include "AttackAction.h"
#include "Multiplier.h"
#include "NamedObjectContext.h"
#include "RaidCombatHelpers.h"
#include "RaidRows.h"
#include "Strategy.h"
#include "Trigger.h"

class PlayerbotAI;

class RaidPrePullStepTrigger : public Trigger
{
public:
    static constexpr char const* Name = "raid prepull step";

    RaidPrePullStepTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class RaidPrePullStepAction : public Action
{
public:
    static constexpr char const* Name = "raid prepull step";

    RaidPrePullStepAction(PlayerbotAI* botAI) : Action(botAI, Name) {}
    bool Execute(Event event) override;
};

class RaidPrePullRunTrigger : public Trigger
{
public:
    static constexpr char const* Name = "raid prepull run";

    RaidPrePullRunTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class RaidPrePullRunAction : public AttackAction
{
public:
    static constexpr char const* Name = "raid prepull run";

    RaidPrePullRunAction(PlayerbotAI* botAI) : AttackAction(botAI, Name) {}
    bool Execute(Event event) override;
};

class RaidPrePullRestTrigger : public Trigger
{
public:
    static constexpr char const* Name = "raid prepull rest";

    RaidPrePullRestTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class RaidPrePullGuardMultiplier : public Multiplier
{
public:
    RaidPrePullGuardMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "raid prepull guard") {}
    float GetValue(Action* action) override;

private:
    enum class Guard : uint8
    {
        None,
        Rest,
        Everyone,
        Tanks,
        Form,
        Walk
    };

    RaidActionCache<Guard> _guards;
};

class RaidWaitingWalkTrigger : public Trigger
{
public:
    static constexpr char const* Name = "raid waiting walk";

    RaidWaitingWalkTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override;
};

class RaidWaitingWalkAction : public RaidRows::RaidWalkAction
{
public:
    static constexpr char const* Name = "raid waiting walk";

    RaidWaitingWalkAction(PlayerbotAI* botAI);
};

class RaidWaitingHoldMultiplier : public Multiplier
{
public:
    RaidWaitingHoldMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "raid waiting hold") {}
    float GetValue(Action* action) override;

private:
    enum class Hold : uint8
    {
        None,
        Everyone,
        Tanks,
        Walking
    };

    RaidActionCache<Hold> _holds;
};

class RaidPrePullStrategy : public Strategy
{
public:
    RaidPrePullStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}
    std::string const getName() override { return "raid prepull"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};

class RaidPrePullStrategyContext : public NamedObjectContext<Strategy>
{
public:
    RaidPrePullStrategyContext() { Register<RaidPrePullStrategy>("raid prepull"); }
};

class RaidPrePullTriggerContext : public NamedObjectContext<Trigger>
{
public:
    RaidPrePullTriggerContext()
    {
        Register<RaidPrePullStepTrigger>("raid prepull step");
        Register<RaidPrePullRunTrigger>("raid prepull run");
        Register<RaidPrePullRestTrigger>("raid prepull rest");
        Register<RaidWaitingWalkTrigger>("raid waiting walk");
    }
};

class RaidPrePullActionContext : public NamedObjectContext<Action>
{
public:
    RaidPrePullActionContext()
    {
        Register<RaidPrePullStepAction>("raid prepull step");
        Register<RaidPrePullRunAction>("raid prepull run");
        Register<RaidWaitingWalkAction>("raid waiting walk");
    }
};

#endif
