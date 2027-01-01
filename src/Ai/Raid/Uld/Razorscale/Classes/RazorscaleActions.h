/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDRAZORSCALEACTIONS_H
#define PLAYERBOTS_ULDRAZORSCALEACTIONS_H

#include "AttackAction.h"
#include "LastMovementValue.h"
#include "MovementActions.h"
#include "Playerbots.h"
#include "RaidRows.h"

namespace UldRazorscale
{
class RazorscaleMove : public MovementAction
{
public:
    using Act = bool (*)(RazorscaleMove&, Player*);

    RazorscaleMove(PlayerbotAI* botAI, std::string const& name, Act act) : MovementAction(botAI, name), _act(act) {}
    bool Execute(Event /*event*/) override
    {
        return _standing.Give(bot, [this] { return _act(*this, bot); });
    }

    using MovementAction::MoveAway;
    using MovementAction::MoveTo;
    using MovementAction::SetNextMovementDelay;

    MoveOutcome StartLeg(RaidRows::Point to, float z, bool exact)
    {
        _leg = to;
        bot->RemoveAurasByType(SPELL_AURA_FEIGN_DEATH);
        return TryMoveTo(bot->GetMapId(), to.x, to.y, z, false, false, true, exact, MovementPriority::MOVEMENT_COMBAT);
    }

    std::optional<RaidRows::Point> Leg() const
    {
        Position const& booked = AI_VALUE(LastMovement&, "last movement").lastMoveShort;
        bool const walks = _leg && bot->isMoving() && booked.GetExactDist2d(_leg->x, _leg->y) < 0.1f;
        return walks ? _leg : std::nullopt;
    }

    bool LetGo()
    {
        _standing.Forget();
        return false;
    }

private:
    Act _act;
    std::optional<RaidRows::Point> _leg;
    RaidRows::StandingWalk _standing;
};

class RazorscaleHold : public AttackAction
{
public:
    using Act = bool (*)(RazorscaleHold&, Player*);

    RazorscaleHold(PlayerbotAI* botAI, std::string const& name, Act act) : AttackAction(botAI, name), _act(act) {}
    bool Execute(Event /*event*/) override
    {
        return _standing.Give(bot, [this] { return _act(*this, bot); });
    }

    using MovementAction::MoveNear;
    using MovementAction::MoveTo;

private:
    Act _act;
    RaidRows::StandingWalk _standing;
};

inline RaidRows::RowAction Move(RazorscaleMove::Act act) { return RaidRows::MakeRow<RazorscaleMove>(act); }
inline RaidRows::RowAction Hold(RazorscaleHold::Act act) { return RaidRows::MakeRow<RazorscaleHold>(act); }
}

#endif
