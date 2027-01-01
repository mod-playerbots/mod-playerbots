/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Carrier.h"
#include "SpellAuras.h"
#include "Timer.h"
#include "XT002Formation.h"
#include "XT002Hazards.h"
#include "XT002State.h"
#include <limits>
#include <tuple>

namespace UldXT002
{
namespace
{
constexpr int LIGHT_DETOUR_POINTS = 8;
constexpr float LIGHT_ARRIVED = 1.0f;
constexpr float SAME_SPOT = 1.0f;
constexpr float KEPT_CELL_CROWD_SLACK = 2.0f;
constexpr float KEPT_CELL_LANE_BONUS = 0.5f;

struct Lot
{
    Position origin;
    float yDirection;
    int columns = ULDUAR_XT002_BOMB_GRID_X_CELLS;
};

struct Cell
{
    Position at;
    float distance;
    float lane;
    bool tooLate;
    bool crowded;
    bool tight;

    auto Rank() const { return std::make_tuple(tooLate, -lane, crowded, tight, distance); }
};

std::vector<Lot> LotsOf(Player* bot)
{
    if (ViewOf(bot).melee)
        return {{ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_MELEE, -1.0f, ULDUAR_XT002_BOMB_GRID_X_CELLS_MELEE}};

    return {{ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_RANGED_SOUTH, -1.0f},
            {ULDUAR_XT002_GRAVITY_BOMB_ORIGIN_RANGED_NORTH, 1.0f}};
}

Point CellAt(Lot const& lot, int column, int row)
{
    return {lot.origin.GetPositionX() + column * ULDUAR_XT002_BOMB_GRID_STEP,
            lot.origin.GetPositionY() + lot.yDirection * row * ULDUAR_XT002_BOMB_GRID_STEP};
}

bool InsideLot(Player* bot)
{
    auto const between = [](float value, float one, float other)
    {
        return value >= std::min(one, other) - ULDUAR_XT002_BOMB_CELL_REENGAGE &&
               value <= std::max(one, other) + ULDUAR_XT002_BOMB_CELL_REENGAGE;
    };
    return std::ranges::any_of(LotsOf(bot),
                               [&](Lot const& lot)
                               {
                                   Point const first = CellAt(lot, 0, 0);
                                   Point const last =
                                       CellAt(lot, lot.columns - 1, ULDUAR_XT002_BOMB_GRID_Y_CELLS - 1);
                                   return between(bot->GetPositionX(), first.x, last.x) &&
                                          between(bot->GetPositionY(), first.y, last.y);
                               });
}

std::vector<Cell> FreeCells(Player* bot, Point heading, std::vector<Point> const& puddles, float reach)
{
    std::vector<Point> const raiders = ViewOf(bot).bomb ? OtherRaiders(bot) : std::vector<Point>();
    std::vector<Cell> cells;
    for (Lot const& lot : LotsOf(bot))
        for (int cell = 0; cell < lot.columns * ULDUAR_XT002_BOMB_GRID_Y_CELLS; ++cell)
        {
            Point const at = CellAt(lot, cell % lot.columns, cell / lot.columns);
            float const room = Room(puddles, at);
            if (room < ULDUAR_XT002_VOID_ZONE_RADIUS)
                continue;

            float const distance = Distance(At(bot), at);
            bool const kept = distance > ULDUAR_XT002_BOMB_CELL_ARRIVED && Distance(heading, at) < SAME_SPOT;
            bool const crowded =
                Room(raiders, at) < ULDUAR_XT002_GRAVITY_BOMB_PULL_RADIUS - (kept ? KEPT_CELL_CROWD_SLACK : 0.0f);
            cells.push_back({.at = Position(at.x, at.y, lot.origin.GetPositionZ()),
                             .distance = distance,
                             .lane = LaneRoom(puddles, At(bot), at, ULDUAR_XT002_BOMB_APPROACH_CLEARANCE) +
                                     (kept && !crowded ? KEPT_CELL_LANE_BONUS : 0.0f),
                             .tooLate = distance + ULDUAR_XT002_BOMB_CELL_ARRIVED > reach,
                             .crowded = crowded,
                             .tight = room < ULDUAR_XT002_BOMB_CELL_PREFERRED_CLEARANCE});
        }

    std::ranges::stable_sort(cells, {}, &Cell::Rank);
    return cells;
}

float BombReach(Player* bot)
{
    Aura* bomb = bot->GetAura(BombSpell(bot));
    if (!bomb)
        return std::numeric_limits<float>::max();

    int32 const leftMs = bomb->GetDuration() - static_cast<int32>(ULDUAR_XT002_BOMB_TRAVEL_MARGIN_MS);
    return bot->GetSpeed(MOVE_RUN) * std::max(0, leftMs) / IN_MILLISECONDS;
}

bool StopShortOf(RaidWalkAction& walker, Player* bot, Point cell, float reach, std::vector<Point> const& puddles)
{
    float const run = Distance(At(bot), cell);
    if (run <= 0.0f || reach <= ULDUAR_XT002_BOMB_CELL_ARRIVED)
        return false;

    Point const stop = Ahead(At(bot), Bearing(At(bot), cell), std::min(reach, run));
    return Room(puddles, stop) >= ULDUAR_XT002_VOID_ZONE_RADIUS &&
           Room(OtherRaiders(bot), stop) >= ULDUAR_XT002_GRAVITY_BOMB_PULL_RADIUS &&
           walker.Take({Position(stop.x, stop.y, bot->GetPositionZ())}, 1);
}

std::optional<bool> ParkPuddle(RaidWalkAction& walker, Player* bot, std::vector<Point> const& puddles)
{
    XT002Mine& mine = MineOf(bot);
    float const reach = BombReach(bot);
    std::vector<Cell> const cells = FreeCells(bot, HeadingOf(walker), puddles, reach);
    if (cells.empty())
    {
        mine.parked = false;
        return std::nullopt;
    }

    Cell const& best = cells.front();
    bool const wantClear = !best.tooLate && !best.crowded;
    float nearest = std::numeric_limits<float>::max();
    for (Cell const& cell : cells)
        if (!cell.crowded || !wantClear)
            nearest = std::min(nearest, cell.distance);

    mine.parked = Room(puddles, At(bot)) >= ULDUAR_XT002_VOID_ZONE_RADIUS &&
                  nearest <= (mine.parked ? ULDUAR_XT002_BOMB_CELL_REENGAGE : ULDUAR_XT002_BOMB_CELL_ARRIVED);
    if (mine.parked)
    {
        if (bot->isMoving())
            bot->StopMoving();

        return false;
    }

    std::vector<Position> stands;
    for (Cell const& cell : cells)
        if (!cell.tooLate)
            stands.push_back(cell.at);

    MoveOutcome const outcome = walker.TakeFirst(stands, ULDUAR_XT002_MOVE_CANDIDATE_ATTEMPTS);
    if (outcome == MoveOutcome::NotAllowed)
        return std::nullopt;

    if (outcome != MoveOutcome::NoPath || StopShortOf(walker, bot, PointOf(best.at), reach, puddles))
        return true;

    return std::nullopt;
}

bool BombedUnderLight(Player* bot)
{
    Aura* light = bot->GetAura(LightSpell(bot));
    uint32 const bombSeenMs = MineOf(bot).bombSeenMs;
    if (!light || !bombSeenMs)
        return false;

    uint32 const lightAge = static_cast<uint32>(std::max(0, light->GetMaxDuration() - light->GetDuration()));
    return getMSTimeDiff(bombSeenMs, getMSTime()) <= lightAge;
}

bool HoldsXT002OrPummeller(Player* bot)
{
    XT002View const& view = ViewOf(bot);
    return (view.xt002 && view.xt002->GetVictim() == bot) ||
           std::ranges::any_of(view.npcs, [bot](Unit* unit)
                               { return unit->GetEntry() == PB_NPC_XT002_PUMMELLER && unit->GetVictim() == bot; });
}

bool RunToLightSpot(RaidWalkAction& walker, Player* bot)
{
    std::vector<Point> const puddles = HeartbreakPuddles(bot, bot);
    std::vector<Point> const slots = OtherSlots(bot);
    auto const usable = [&](Point at)
    {
        return Room(puddles, at) >= ULDUAR_XT002_VOID_ZONE_RADIUS &&
               Room(slots, at) >= ULDUAR_XT002_SEARING_LIGHT_SLOT_CLEARANCE;
    };

    Point const spot = PointOf(ULDUAR_XT002_SEARING_LIGHT_SPOT);
    if (bot->GetExactDist(ULDUAR_XT002_SEARING_LIGHT_SPOT) < LIGHT_ARRIVED && usable(spot))
        return false;

    std::vector<Point> stands{spot};
    for (int point = 0; point < LIGHT_DETOUR_POINTS; ++point)
        stands.push_back(
            Ahead(spot, 2.0f * RAID_PI * point / LIGHT_DETOUR_POINTS, ULDUAR_XT002_SEARING_LIGHT_DETOUR));

    std::vector<Point> const raiders = OtherRaiders(bot);
    Point const heading = HeadingOf(walker);
    std::vector<std::pair<std::pair<bool, float>, Position>> options;
    for (Point const& stand : stands)
    {
        if (!usable(stand))
            continue;

        float const room = Room(raiders, stand);
        bool const kept =
            Distance(stand, heading) < SAME_SPOT && room >= ULDUAR_XT002_SEARING_LIGHT_SLOT_CLEARANCE;
        if (kept && Distance(At(bot), stand) < LIGHT_ARRIVED)
            return false;

        options.push_back(
            {{!kept, -room}, Position(stand.x, stand.y, ULDUAR_XT002_SEARING_LIGHT_SPOT.GetPositionZ())});
    }

    return walker.Take(BestFirst(std::move(options)), ULDUAR_XT002_MOVE_CANDIDATE_ATTEMPTS);
}
}

bool CarriesDebuff(Player* bot) { return ViewOf(bot).Carrying() && ViewOf(bot).xt002; }

bool CarryDebuff(RaidWalkAction& walker, Player* bot)
{
    XT002View const& view = ViewOf(bot);
    XT002Mine& mine = MineOf(bot);
    if (!view.Carrying())
        return false;

    if (view.bomb)
        mine.bombSeenMs = getMSTime();

    std::vector<Point> const puddles = HeartbreakPuddles(bot, view.xt002);
    bool const offOwnBomb = !view.bomb && view.heartbreak && BombedUnderLight(bot) && InsideLot(bot);
    if (view.heartbreak && (view.bomb || offOwnBomb))
    {
        if (std::optional<bool> const parking = ParkPuddle(walker, bot, puddles))
            return *parking;

        if (offOwnBomb)
            return false;
    }
    else
        mine.parked = false;

    if (!view.bomb)
        return !(view.tank && (!view.heartbreak || HoldsXT002OrPummeller(bot))) && RunToLightSpot(walker, bot);

    std::vector<Berth> berths;
    for (Point const& raider : OtherRaiders(bot))
        berths.emplace_back(raider, ULDUAR_XT002_DEBUFF_CLEAR_RADIUS);

    for (Point const& puddle : puddles)
        berths.emplace_back(puddle, ULDUAR_XT002_VOID_ZONE_RADIUS);

    return WalkClearOf(walker, bot, berths);
}
}
