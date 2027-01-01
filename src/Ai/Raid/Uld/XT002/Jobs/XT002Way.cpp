/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Way.h"
#include "XT002State.h"
#include <limits>

namespace UldXT002
{
namespace
{
constexpr float WAY_ROOM = 7.75f;
constexpr float WAY_PLANNED_ROOM = 8.2f;
constexpr float WAY_END_SLACK = 0.1f;
constexpr float WAY_RING_RADIUS = 10.0f;
constexpr int WAY_RING_POINTS = 8;
constexpr float WAY_REACHED = 1.0f;
constexpr float WAY_WALL_ROOM = 1.0f;
constexpr float NO_WAY = std::numeric_limits<float>::max();

struct Stop
{
    Point at;
    float yards = NO_WAY;
    size_t before = 0;
    bool done = false;
};

bool LaneClear(std::vector<Point> const& puddles, Point from, Point to, float yards)
{
    return std::ranges::all_of(puddles,
                               [&](Point puddle)
                               {
                                   float const ends = std::min(Distance(puddle, from), Distance(puddle, to));
                                   return DistanceToLane(puddle, from, to) >= std::min(yards, ends - WAY_END_SLACK);
                               });
}

std::vector<Stop> StopsBetween(std::vector<Point> const& puddles, Point from, Point to)
{
    std::vector<Stop> stops{{.at = from, .yards = 0.0f}, {.at = to}};
    for (Point const& puddle : puddles)
        for (int step = 0; step < WAY_RING_POINTS; ++step)
        {
            Point const at = Ahead(puddle, 2.0f * RAID_PI * step / WAY_RING_POINTS, WAY_RING_RADIUS);
            if (at.x <= ULDUAR_XT002_EAST_WALL_X - WAY_WALL_ROOM && Room(puddles, at) >= WAY_PLANNED_ROOM)
                stops.push_back({.at = at});
        }

    return stops;
}

std::optional<Point> FirstLeg(std::vector<Point> const& puddles, Point from, Point to)
{
    std::vector<Stop> stops = StopsBetween(puddles, from, to);
    while (!stops[1].done)
    {
        auto const next =
            std::ranges::min_element(stops, {}, [](Stop const& stop) { return stop.done ? NO_WAY : stop.yards; });
        if (next->done || next->yards == NO_WAY)
            return std::nullopt;

        next->done = true;
        size_t const index = next - stops.begin();
        for (Stop& stop : stops)
        {
            float const yards = next->yards + Distance(next->at, stop.at);
            if (stop.done || yards >= stop.yards ||
                !LaneClear(puddles, next->at, stop.at, index ? WAY_PLANNED_ROOM : WAY_ROOM))
                continue;

            stop.yards = yards;
            stop.before = index;
        }
    }

    size_t leg = 1;
    while (stops[leg].before)
        leg = stops[leg].before;

    return stops[leg].at;
}

std::optional<Position> StandAtTarget(Player* bot)
{
    XT002View const& view = ViewOf(bot);
    Unit* target = view.melee && view.heartbreak ? CurrentTargetOf(bot) : nullptr;
    if (!target || target->GetVictim() == bot)
        return std::nullopt;

    float const reach = MeleeStandReach(bot, target);
    if (Distance(At(bot), At(target)) <= reach)
        return std::nullopt;

    Point const stand = Ahead(At(target), Bearing(At(target), At(bot)), reach);
    return Position(stand.x, stand.y, target->GetPositionZ());
}
}

bool BehindPuddles(Player* bot)
{
    std::optional<Position> const stand = StandAtTarget(bot);
    return stand && !LaneClear(HeartbreakPuddles(bot, bot), At(bot), PointOf(*stand), WAY_ROOM);
}

bool WalkAroundPuddles(RaidWalkAction& walker, Player* bot, Position const& goal)
{
    XT002Mine& mine = MineOf(bot);
    std::vector<Point> const puddles = HeartbreakPuddles(bot, bot);
    Point const from = At(bot);
    if (!LaneClear(puddles, from, PointOf(goal), WAY_ROOM))
    {
        bool const underWay = mine.legBookedMs && mine.legBookedMs == walker.Booked().msTime;
        std::optional<Point> const leg =
            underWay && Distance(from, mine.leg) > WAY_REACHED && LaneClear(puddles, from, mine.leg, WAY_ROOM)
                ? mine.leg
                : FirstLeg(puddles, from, PointOf(goal));
        MoveOutcome const outcome =
            leg ? walker.TakeFirst({Position(leg->x, leg->y, bot->GetPositionZ())}, 1) : MoveOutcome::NoPath;
        if (outcome == MoveOutcome::Issued)
        {
            mine.leg = *leg;
            mine.legBookedMs = walker.Booked().msTime;
        }
        if (outcome != MoveOutcome::NoPath)
            return outcome == MoveOutcome::Issued;
    }

    return walker.WalkTo(goal, MovementPriority::MOVEMENT_COMBAT, true);
}

bool WalkBackToTarget(RaidWalkAction& walker, Player* bot)
{
    std::optional<Position> const stand = StandAtTarget(bot);
    return stand && WalkAroundPuddles(walker, bot, *stand);
}
}
