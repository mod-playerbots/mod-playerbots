/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAIDROWS_H
#define PLAYERBOTS_RAIDROWS_H

#include "AttackAction.h"
#include "MovementActions.h"
#include "Multiplier.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidDirectTargeting.h"
#include "RaidEncounter.h"
#include "RaidGeometry.h"
#include "RaidRedirectThreat.h"
#include "RaidSplash.h"
#include "Trigger.h"
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class GameObject;
class LastMovement;

namespace RaidRows
{
inline constexpr float STAND_TOLERANCE = 2.0f;

struct Stand
{
    Point at;
    float tolerance = STAND_TOLERANCE;
    bool forced = false;
    std::optional<float> z;
};

using RowTrigger = std::function<Trigger*(PlayerbotAI*, std::string const&)>;
using RowAction = std::function<Action*(PlayerbotAI*, std::string const&)>;

class RaidRowBuilder
{
public:
    explicit RaidRowBuilder(EncounterBuilder& builder) : _builder(builder) {}

    void Node(std::string const& trigger, RowTrigger makeTrigger, std::string const& action, RowAction makeAction,
              float priority, EncounterRow flag = EncounterRow::Plain)
    {
        if (flag == EncounterRow::Mover)
            _movers.push_back(action);
        _builder.Node(
            trigger, [=](PlayerbotAI* botAI) { return makeTrigger(botAI, trigger); }, action,
            [=](PlayerbotAI* botAI) { return makeAction(botAI, action); }, priority, flag);
    }

    void KeepStandingWalk(char const* name) const;

private:
    EncounterBuilder& _builder;
    std::vector<std::string> _movers;
};

template <bool (*Holds)(Player*)>
bool Rule(PlayerbotAI* botAI)
{
    return Holds(botAI->GetBot());
}

bool ResolveStand(Player* bot, Stand const& stand, float& x, float& y, float& z);
PlayerbotAI* AiOf(Player* bot);
Unit* CurrentTargetOf(Player* bot);

bool WalkGoesOn(Player* bot);

class StandingWalk
{
public:
    template <class Order>
    bool Give(Player* bot, Order const& order)
    {
        uint32 const before = Booked(bot);
        return Note(bot, before, order());
    }

    void Forget() { _order = 0; }

private:
    static uint32 Booked(Player* bot);
    bool Note(Player* bot, uint32 before, bool given);

    uint32 _order = 0;
};

class RaidVeto : public Multiplier
{
public:
    using Vetoes = bool (*)(Player*, Action*, RaidSplashCache&);

    RaidVeto(PlayerbotAI* botAI, char const* name, Vetoes vetoes) : Multiplier(botAI, name), _vetoes(vetoes) {}
    float GetValue(Action* action) override { return _vetoes(bot, action, _splash) ? 0.0f : 1.0f; }

private:
    Vetoes _vetoes;
    RaidSplashCache _splash;
};

class RaidRowTrigger : public Trigger
{
public:
    using Due = std::function<bool(Player*)>;

    RaidRowTrigger(PlayerbotAI* botAI, std::string const& name, Due due, int32 checkInterval = 1)
        : Trigger(botAI, name, checkInterval), _due(std::move(due)) {}
    bool IsActive() override { return _due(bot); }

private:
    Due _due;
};

class RaidPickTrigger : public Trigger
{
public:
    using Pick = std::function<Unit*(Player*)>;

    RaidPickTrigger(PlayerbotAI* botAI, std::string const& name, Pick pick)
        : Trigger(botAI, name), _pick(std::move(pick))
    {
    }
    bool IsActive() override;

private:
    Pick _pick;
};

class RaidDoAction : public Action
{
public:
    using Act = std::function<bool(Player*)>;

    RaidDoAction(PlayerbotAI* botAI, std::string const& name, Act act) : Action(botAI, name), _act(std::move(act)) {}
    bool Execute(Event /*event*/) override { return _act(bot); }

private:
    Act _act;
};

template <class Base>
class RaidWalker : public Base
{
public:
    using Base::Base;

    bool Go(Stand const& stand)
    {
        Player* const bot = this->bot;
        if (bot->GetExactDist2d(stand.at.x, stand.at.y) <= stand.tolerance)
            return false;

        if (stand.forced && bot->IsMovementPreventedByCasting())
            bot->InterruptNonMeleeSpells(true);

        float x, y, z;
        MovementPriority const priority =
            stand.forced ? MovementPriority::MOVEMENT_FORCED : MovementPriority::MOVEMENT_COMBAT;
        return ResolveStand(bot, stand, x, y, z) &&
               this->MoveTo(bot->GetMapId(), x, y, z, false, false, false, false, priority, true);
    }
};

class RaidMoveAction : public RaidWalker<MovementAction>
{
public:
    using Where = std::function<std::optional<Stand>(Player*)>;

    RaidMoveAction(PlayerbotAI* botAI, std::string const& name, Where where)
        : RaidWalker(botAI, name), _where(std::move(where)) {}
    bool Execute(Event event) override;

private:
    Where _where;
    StandingWalk _standing;
};

class RaidWalkAction : public MovementAction
{
public:
    using Walk = std::function<bool(RaidWalkAction&, Player*)>;

    RaidWalkAction(PlayerbotAI* botAI, std::string const& name, Walk walk, bool onFreeLegs)
        : MovementAction(botAI, name), _walk(std::move(walk)), _onFreeLegs(onFreeLegs) {}
    bool isPossible() override { return !_onFreeLegs || bot->CanFreeMove(); }
    bool Execute(Event event) override;

    using MovementAction::JumpTo;
    using MovementAction::MoveInside;
    using MovementAction::MoveTo;
    using MovementAction::TryMoveTo;
    bool WalkTo(Position const& dest, MovementPriority priority = MovementPriority::MOVEMENT_COMBAT,
                bool lessDelay = false);
    MoveOutcome TakeFirst(std::vector<Position> const& stands, std::size_t attempts);
    bool Take(std::vector<Position> const& stands, std::size_t attempts);
    void BreakPinningCast();
    LastMovement& Booked();
    void ReleaseStalledWalk(uint32 stallMs);
    bool LetGo();

private:
    Walk _walk;
    bool _onFreeLegs;
    StandingWalk _standing;
};

class RaidPortalAction : public MovementAction
{
public:
    using Portal = std::function<GameObject*(Player*)>;

    RaidPortalAction(PlayerbotAI* botAI, std::string const& name, Portal portal)
        : MovementAction(botAI, name), _portal(std::move(portal)) {}
    bool Execute(Event event) override;

private:
    Portal _portal;
};

class RaidTankAction : public RaidWalker<AttackAction>
{
public:
    using Hold = std::function<bool(RaidTankAction&, Player*)>;

    RaidTankAction(PlayerbotAI* botAI, std::string const& name, Hold hold)
        : RaidWalker(botAI, name), _hold(std::move(hold)) {}
    bool Execute(Event event) override;

    using AttackAction::Attack;
    void Face(Unit* target);
    void Leave(Unit* target);
    bool StandStill();

private:
    Hold _hold;
    StandingWalk _standing;
};

class RaidPickAction : public RaidDirectAttackAction
{
public:
    using Pick = RaidPickTrigger::Pick;
    using After = void (*)(Player*, Unit*);

    RaidPickAction(PlayerbotAI* botAI, std::string const& name, Pick pick, After after)
        : RaidDirectAttackAction(botAI, name), _pick(std::move(pick)), _after(after) {}
    bool Execute(Event event) override;

private:
    Pick _pick;
    After _after;
};

class RaidRedirectAction : public RaidRedirectThreatAction
{
public:
    using Tank = Player* (*)(Player*);
    using Dump = Unit* (*)(Player*);

    RaidRedirectAction(PlayerbotAI* botAI, std::string const& name, Tank tank, Dump dump)
        : RaidRedirectThreatAction(botAI, name), _tank(tank), _dump(dump) {}

protected:
    Player* GetRedirectTank() override { return _tank(bot); }
    Unit* GetThreatDumpTarget() override { return _dump(bot); }

private:
    Tank _tank;
    Dump _dump;
};

template <class Decide>
RowTrigger When(Decide decide, int32 checkInterval = 1)
{
    return [=](PlayerbotAI* botAI, std::string const& name)
    {
        return new RaidRowTrigger(
            botAI, name, [decide](Player* bot) { return static_cast<bool>(decide(bot)); }, checkInterval);
    };
}

inline RowTrigger WhenOffPick(RaidPickTrigger::Pick pick)
{
    return [pick](PlayerbotAI* botAI, std::string const& name) { return new RaidPickTrigger(botAI, name, pick); };
}

template <class Made, class... Args>
RowAction MakeRow(Args... args)
{
    return [=](PlayerbotAI* botAI, std::string const& name) { return new Made(botAI, name, args...); };
}

using Button = uint32 (*)(Player* bot);

inline RowTrigger WhenReady(Button button)
{
    return When([button](Player* bot) { return button(bot) != 0; });
}

inline RowAction Do(RaidDoAction::Act act) { return MakeRow<RaidDoAction>(act); }
inline RowAction Press(Button button)
{
    return Do(
        [=](Player* bot)
        {
            uint32 const spellId = button(bot);
            return spellId && AiOf(bot)->CastSpell(spellId, bot);
        });
}
template <class Target, class Spell>
RowAction Cast(Spell spell, Target target)
{
    return Do(
        [=](Player* bot)
        {
            Unit* unit = target(bot);
            return unit && AiOf(bot)->CastSpell(spell, unit);
        });
}
inline Unit* Self(Player* bot) { return bot; }
inline RowAction MoveTo(RaidMoveAction::Where where) { return MakeRow<RaidMoveAction>(where); }
inline RowAction Walk(RaidWalkAction::Walk walk, bool onFreeLegs = false)
{
    return MakeRow<RaidWalkAction>(walk, onFreeLegs);
}
inline RowAction Tank(RaidTankAction::Hold hold) { return MakeRow<RaidTankAction>(hold); }
inline RowAction Redirect(RaidRedirectAction::Tank tank, RaidRedirectAction::Dump dump)
{
    return MakeRow<RaidRedirectAction>(tank, dump);
}
inline RowAction AttackPick(RaidPickAction::Pick pick, RaidPickAction::After after = nullptr)
{
    return MakeRow<RaidPickAction>(pick, after);
}
inline RowAction UsePortal(RaidPortalAction::Portal portal) { return MakeRow<RaidPortalAction>(portal); }
}

#endif
