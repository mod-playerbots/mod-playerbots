/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironBarrage.h"
#include "MimironHazards.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace UldMimiron
{
namespace
{
constexpr float TWO_PI = 2.0f * RAID_PI;
constexpr float CLEARANCE = ULDUAR_MIMIRON_BARRAGE_HALF_ANGLE + ULDUAR_MIMIRON_BARRAGE_MARGIN;
constexpr int FIRE_CLEAR_SCORE = 1;
constexpr int MINE_CLEAR_SCORE = 2;

struct RingStep
{
    float heading = 0.0f;
    float radius = 0.0f;
    int score = -1;
};

struct Ring
{
    MimironMover& mover;
    Player* bot;
    Unit* vx001;
    MimironBarrageWindow window;
    bool melee;
    float bearing;
    float cw;
    float radius;
    float radiusMin;
    float radiusMax;

    Position Orbit(float heading, float yards) const { return Out(vx001->GetPosition(), heading, yards); }

    std::vector<float> Radii(float maxShift) const
    {
        std::vector<float> radii;
        for (float const shift : ULDUAR_MIMIRON_BARRAGE_RADIUS_SHIFTS)
            if (radius + shift >= radiusMin && radius + shift <= radiusMax && std::fabs(shift) <= maxShift)
                radii.push_back(radius + shift);

        return radii;
    }

    bool Clean(Position const& spot) const
    {
        MimironFloor const& floor = FloorOf(bot);
        Point const at = PointOf(spot);
        return FireSafe(floor, at) && BombSafe(floor, at) && RocketSafe(floor, at) &&
               !InSpray(floor, at, ULDUAR_MIMIRON_FIREBOT_SPRAY_STAND_HALF_WIDTH);
    }

    std::optional<float> CleanOffset(float from, float direction, float span) const
    {
        std::vector<float> const radii = Radii(std::numeric_limits<float>::max());
        for (float offset = 0.0f; offset <= span; offset += ULDUAR_MIMIRON_BARRAGE_REFUGE_PROBE)
            for (float const yards : radii)
                if (Clean(Orbit(from + direction * offset, yards)))
                    return offset;

        return std::nullopt;
    }

    void Run(Position const& to)
    {
        bot->CastStop();
        mover.Leg(to, MovementPriority::MOVEMENT_FORCED);
    }

    RingStep PickOnArc(float turn, float maxShift, bool canIssue) const
    {
        MimironFloor const& floor = FloorOf(bot);
        RingStep pick{Position::NormalizeOrientation(bearing + turn), radius};
        for (float const yards : Radii(maxShift))
        {
            Position const spot = Orbit(pick.heading, yards);
            Point const at = PointOf(spot);
            if (!Clean(spot))
                continue;

            int score = LegFireSafe(At(bot), floor, at) ? FIRE_CLEAR_SCORE : 0;
            if (MineSafe(floor, at) && LegMineSafe(At(bot), floor, at) &&
                (score + MINE_CLEAR_SCORE <= pick.score || !canIssue || PathMineSafe(bot, floor, spot)))
                score += MINE_CLEAR_SCORE;

            if (score > pick.score)
            {
                pick.radius = yards;
                pick.score = score;
            }

            if (score == FIRE_CLEAR_SCORE + MINE_CLEAR_SCORE)
                break;
        }

        return pick;
    }

    bool Step(float remaining)
    {
        float const fullArc = std::min(std::fabs(remaining), ULDUAR_MIMIRON_BARRAGE_STEP);

        mover.UpdateMovementState();
        bool const canIssue = !mover.IsWaitingForLastMove(MovementPriority::MOVEMENT_FORCED);
        RingStep step =
            PickOnArc(std::copysign(fullArc, remaining), std::numeric_limits<float>::max(), canIssue);
        if (canIssue && step.score < MINE_CLEAR_SCORE && !FloorOf(bot).mines.empty())
        {
            for (float const arc : ULDUAR_MIMIRON_BARRAGE_SHORT_STEPS)
            {
                if (arc >= fullArc)
                    continue;

                RingStep const shorter =
                    PickOnArc(std::copysign(arc, remaining), 2.0f * radius * std::sin(0.5f * arc), canIssue);
                if (shorter.score < MINE_CLEAR_SCORE)
                    continue;

                step = shorter;
                break;
            }
        }

        Run(Orbit(step.heading, step.radius));
        AiOf(bot)->SetNextCheckDelay(100);
        return true;
    }

    bool StepWhileClear()
    {
        if (bot->GetExactDist2d(vx001) < ULDUAR_MIMIRON_BARRAGE_BOUNDARY)
        {
            Run(Orbit(bearing, radius));
            return true;
        }

        if (BurningAt(FloorOf(bot), At(bot)))
        {
            std::optional<float> const clockwise = CleanOffset(bearing, -1.0f, TWO_PI - CLEARANCE - cw);
            std::optional<float> const counter = CleanOffset(bearing, 1.0f, cw - window.sweep - CLEARANCE);
            if (clockwise && (!counter || *clockwise <= *counter))
                return Step(-*clockwise);

            if (counter)
                return Step(*counter);
        }

        Position const inward = Orbit(bearing, radius);
        if (melee && bot->GetExactDist2d(vx001) > radius + 1.0f && MineSafe(FloorOf(bot), PointOf(inward)) &&
            Clean(inward))
        {
            Run(inward);
            return true;
        }

        return false;
    }

    bool GoesClockwise() const
    {
        if (cw > window.sweep + CLEARANCE)
            return false;

        if (cw > ULDUAR_MIMIRON_BARRAGE_HALF_ANGLE)
            return true;

        float const turnRate = radius > 0.0f ? bot->GetSpeed(MOVE_RUN) / radius : 0.0f;
        if (window.untilLive > 0.0f && turnRate > 0.0f &&
            (cw + CLEARANCE) / turnRate <= window.untilLive - ULDUAR_MIMIRON_BARRAGE_IGNITION_BUFFER)
            return false;

        float const sweepRate = window.untilLive > 0.0f ? 0.0f : window.rate;
        float const outCounter = (cw + ULDUAR_MIMIRON_BARRAGE_HALF_ANGLE) / (turnRate + sweepRate);
        float const outClockwise = turnRate > sweepRate
                                       ? (ULDUAR_MIMIRON_BARRAGE_HALF_ANGLE - cw) / (turnRate - sweepRate)
                                       : std::numeric_limits<float>::max();
        return outClockwise < outCounter;
    }

    bool StepOut()
    {
        float const direction = GoesClockwise() ? -1.0f : 1.0f;
        float remaining = direction * Position::NormalizeOrientation(direction < 0.0f ? window.sweep + CLEARANCE - cw
                                                                                      : cw + CLEARANCE);

        MimironFloor const& floor = FloorOf(bot);
        if (!floor.flames.empty() || !floor.sprayLanes.empty())
        {
            float const refuge = std::max(TWO_PI - 2.0f * CLEARANCE - window.sweep, 0.0f);
            remaining += direction * CleanOffset(bearing + remaining, direction, refuge).value_or(0.0f);
        }

        return std::fabs(remaining) * radius >= 1.0f && Step(remaining);
    }
};
}

bool BarrageDue(Player* bot) { return BarrageUp(ViewOf(bot).vx001); }

bool RunFromBarrage(MimironMover& mover, Player* bot)
{
    Unit* const vx001 = ViewOf(bot).vx001;
    std::optional<MimironBarrageWindow> const& window = BarrageOf(bot);
    if (!BarrageDue(bot) || !window)
        return false;

    bool const melee = !ViewOf(bot).ranged;
    float const bearing = Bearing(At(vx001), At(bot));
    float const nearest = vx001->GetCombatReach() + (melee ? ULDUAR_MIMIRON_BARRAGE_MELEE_RING_MARGIN
                                                           : ULDUAR_MIMIRON_BARRAGE_RING_MARGIN);
    float const radius =
        melee ? nearest : std::clamp(bot->GetExactDist2d(vx001), nearest, ULDUAR_MIMIRON_SPREAD_RADIUS_MAX);
    Ring ring{mover,
              bot,
              vx001,
              *window,
              melee,
              bearing,
              Position::NormalizeOrientation(window->lead - bearing),
              radius,
              melee ? ULDUAR_MIMIRON_BARRAGE_MELEE_RING_MIN : nearest,
              melee ? radius : ULDUAR_MIMIRON_SPREAD_RADIUS_MAX};

    if (ring.cw > window->sweep + CLEARANCE && ring.cw < TWO_PI - CLEARANCE)
        return ring.StepWhileClear();

    return ring.StepOut();
}
}
