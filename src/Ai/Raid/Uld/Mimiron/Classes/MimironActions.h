/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONACTIONS_H
#define PLAYERBOTS_ULDMIMIRONACTIONS_H

#include "AttackAction.h"
#include "MimironCommon.h"
#include <functional>
#include <string>

namespace UldMimiron
{
enum class MimironFallback : uint8
{
    None,
    OnFloor,
    Straight,
    LeastBurn,
};

struct MimironFlee
{
    Point from = {};
    float distance = 0.0f;
    float clearRadius = 0.0f;
    MovementPriority priority = MovementPriority::MOVEMENT_FORCED;
    bool interrupt = false;
    MimironFallback fallback = MimironFallback::None;
    bool allowFire = false;
    bool sirenScreen = true;
    bool sectorScreen = false;
    bool frostBomb = false;
    std::optional<float> toward = std::nullopt;
    bool clumpScreen = true;
    bool relaxed = false;
    std::optional<float> farFrom = std::nullopt;
    bool keepsLeg = false;
};

class MimironMover : public MovementAction
{
public:
    using Move = bool (*)(MimironMover&, Player*);

    MimironMover(PlayerbotAI* botAI, std::string const& name, Move move) : MovementAction(botAI, name), _move(move) {}
    bool Execute(Event event) override;

    using MovementAction::IsDuplicateMove;
    using MovementAction::IsWaitingForLastMove;
    using MovementAction::UpdateMovementState;

    bool Leg(Position const& to, MovementPriority priority = MovementPriority::MOVEMENT_COMBAT);
    MoveOutcome TryLeg(Position const& to);
    bool Flee(MimironFlee const& flee);
    bool Toward(Point to, MimironFlee flee);

private:
    MoveOutcome Order(Position const& to, MovementPriority priority);
    bool FallBack(MimironFlee const& flee, float holderRadius);
    bool FanOnFloor(Point from, float distance);
    bool FleeThroughLeastFire(MimironFlee const& flee, std::function<bool(Point)> const& safe);

    Move _move;
    StandingWalk _standing;
    bool _repeats = false;
};

class MimironFighter : public AttackAction
{
public:
    using Fight = bool (*)(MimironFighter&, Player*);

    MimironFighter(PlayerbotAI* botAI, std::string const& name, Fight fight)
        : AttackAction(botAI, name), _fight(fight) {}
    bool Execute(Event /*event*/) override { return _fight(*this, bot); }

    using AttackAction::Attack;
    MoveOutcome TryLeg(Position const& to);

private:
    Fight _fight;
};

bool MidCast(Player* bot);
uint32 LastMoveMs(Player* bot);

inline RowAction Run(MimironMover::Move move) { return MakeRow<MimironMover>(move); }
inline RowAction Fight(MimironFighter::Fight fight) { return MakeRow<MimironFighter>(fight); }
}

#endif
