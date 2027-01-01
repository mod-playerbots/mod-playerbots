/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironHazards.h"
#include "Creature.h"
#include "Map.h"
#include "MimironState.h"
#include "MimironTanks.h"
#include "PathGenerator.h"
#include "Playerbots.h"
#include "ServerFacade.h"
#include "SpellAuras.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace UldMimiron
{
namespace
{
Point ClosestOnLeg(Point from, Point to, Point node)
{
    float const dx = to.x - from.x;
    float const dy = to.y - from.y;
    float const lengthSq = dx * dx + dy * dy;
    float const t =
        lengthSq > 0.0f ? std::clamp(((node.x - from.x) * dx + (node.y - from.y) * dy) / lengthSq, 0.0f, 1.0f) : 0.0f;
    return {from.x + t * dx, from.y + t * dy};
}

MimironBombBot ReadBombBot(Creature* bombBot)
{
    Unit* const victim = ServerFacade::instance().GetChaseTarget(bombBot);
    Point const bomb = At(bombBot);
    Point const centre = victim ? At(victim) : bomb;
    float const reach = std::min(Distance(centre, bomb), ULDUAR_MIMIRON_BOMB_BOT_DETONATION_REACH);
    return {victim ? victim->GetGUID() : ObjectGuid::Empty, bomb, centre, Ahead(centre, Bearing(centre, bomb), reach)};
}

Point OrbitAhead(Point now, float seconds)
{
    Point const centre = PointOf(ULDUAR_MIMIRON_ROOM_CENTER);
    float const radius = Distance(centre, now);
    if (radius < 1.0f)
        return now;

    return Ahead(centre, Bearing(centre, now) - ULDUAR_MIMIRON_DB_TARGET_SPEED * seconds / radius, radius);
}

std::optional<MimironBarrageWindow> ReadBarrage(Player* bot)
{
    Unit* vx001 = ViewOf(bot).vx001;
    if (!vx001)
        return std::nullopt;

    float const spinning = SpinningUpSeconds(vx001);
    Aura* const barrage = spinning < 0.0f ? vx001->GetAura(SPELL_P3WX2_LASER_BARRAGE_AURA_1) : nullptr;
    if (spinning < 0.0f && !barrage)
        return std::nullopt;

    MimironBarrageWindow window;
    window.untilLive = std::max(spinning, 0.0f);
    window.lead = vx001->GetOrientation();
    Creature* dbTarget = NearestUnit(bot, NPC_MIMIRON_DB_TARGET, ULDUAR_MIMIRON_DB_TARGET_SEARCH_RANGE);
    if (!dbTarget)
        return window;

    float const fire =
        barrage ? static_cast<float>(barrage->GetDuration()) / IN_MILLISECONDS : ULDUAR_MIMIRON_BARRAGE_FIRE_SECONDS;
    Point const ignition = OrbitAhead(At(dbTarget), window.untilLive);
    Point const finish = OrbitAhead(At(dbTarget), window.untilLive + fire);
    window.lead = Position::NormalizeOrientation(Bearing(At(vx001), ignition));
    window.sweep = Position::NormalizeOrientation(window.lead - Bearing(At(vx001), finish));
    window.rate = fire > 0.0f ? window.sweep / fire : 0.0f;
    return window;
}

std::optional<MimironSector> ReadBurst(Player* bot)
{
    Unit* vx001 = ViewOf(bot).vx001;
    if (!vx001 || vx001->GetVehicleBase())
        return std::nullopt;

    for (Creature* aim : RoomUnits(bot, {NPC_BURST_TARGET}, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE))
        if (aim->HasAura(SPELL_MIMIRON_RAPID_BURST, vx001->GetGUID()))
            return MimironSector{Bearing(At(vx001), At(aim)), ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE};

    if (vx001->HasAura(SPELL_MIMIRON_RAPID_BURST))
        return MimironSector{vx001->GetOrientation(), ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE};

    return std::nullopt;
}

bool SirenScreened(Player* bot)
{
    return bot->GetMap()->Is25ManRaid() &&
           (PlayerbotAI::IsCaster(bot) || PlayerbotAI::IsHeal(bot) || IsBombTank(bot));
}
}

MimironFloor ReadFloor(Player* bot)
{
    std::vector<uint32> entries = {NPC_PROXIMITY_MINE, NPC_ROCKET_STRIKE_N, NPC_BOMB_BOT};
    if (FirefighterOn(bot))
        entries.insert(entries.end(), {NPC_FLAMES_SPREAD, NPC_FROST_BOMB, NPC_EMERGENCY_FIRE_BOT});

    MimironFloor floor;
    std::vector<Point> spread;
    std::vector<Stance> fireBots;
    for (Creature* unit : RoomUnits(bot, entries, sPlayerbotAIConfig.SightDistance))
    {
        switch (unit->GetEntry())
        {
            case NPC_PROXIMITY_MINE:     floor.mines.push_back(At(unit)); break;
            case NPC_ROCKET_STRIKE_N:    floor.rockets.push_back(At(unit)); break;
            case NPC_BOMB_BOT:           floor.bombBots.push_back(ReadBombBot(unit)); break;
            case NPC_FROST_BOMB:         floor.bombs.push_back(At(unit)); break;
            case NPC_EMERGENCY_FIRE_BOT:
                floor.fireBots.push_back(At(unit));
                if (!SprayRests(bot, unit))
                    fireBots.push_back(StanceOf(unit));
                break;
            default:
                spread.push_back(At(unit));
                if (unit->HasAura(SPELL_MIMIRON_FLAMES_AURA))
                    floor.flames.push_back(At(unit));
                break;
        }
    }

    for (Stance const& fireBot : fireBots)
    {
        floor.sprayLanes.push_back(fireBot);
        if (spread.empty())
            continue;

        Point const target =
            *std::ranges::min_element(spread, {}, [&](Point flame) { return Distance(fireBot.at, flame); });
        float const facing = Bearing(fireBot.at, target);
        float const walk = std::max(Distance(fireBot.at, target) - ULDUAR_MIMIRON_FIREBOT_SPRAY_REACH, 0.0f);
        floor.sprayLanes.push_back({Ahead(fireBot.at, facing, walk), facing});
    }

    return floor;
}

MimironFloor const& FloorOf(Player* bot)
{
    return Once(ViewOf(bot).floor,
                [bot]
                {
                    MimironFloor floor = ReadFloor(bot);
                    Unit* mkII = ViewOf(bot).mkII;
                    if (mkII && mkII->FindCurrentSpellBySpellId(SPELL_SHOCK_BLAST))
                        floor.shock = At(mkII);

                    if (ShockMelee(bot))
                        floor.shockReach = ULDUAR_MIMIRON_SHOCK_MELEE_SAFE_DIST;

                    return floor;
                });
}

std::optional<MimironBarrageWindow> const& BarrageOf(Player* bot)
{
    return Once(ViewOf(bot).barrage, [bot] { return ReadBarrage(bot); });
}

bool BarrageSafe(Unit* vx001, std::optional<MimironBarrageWindow> const& window, Point at, float travelSeconds)
{
    if (!window)
        return true;

    Point const muzzle = At(vx001);
    if (Within(muzzle, at, ULDUAR_MIMIRON_BARRAGE_BOUNDARY))
        return false;

    float const clearance = ULDUAR_MIMIRON_BARRAGE_HALF_ANGLE + ULDUAR_MIMIRON_BARRAGE_MARGIN;
    float const rate = window->untilLive > 0.0f ? 0.0f : window->rate;
    float const grown =
        std::min(window->sweep + rate * std::max(travelSeconds, 0.0f), 2.0f * RAID_PI - 2.0f * clearance);
    float const cw = Position::NormalizeOrientation(window->lead - Bearing(muzzle, at));
    return cw > grown + clearance && cw < 2.0f * RAID_PI - clearance;
}

bool InBarrage(Player* bot) { return !BarrageSafe(ViewOf(bot).vx001, BarrageOf(bot), At(bot), 0.0f); }

float TravelSeconds(Player* bot, Point to)
{
    float const speed = bot->GetSpeed(MOVE_RUN);
    return speed > 0.0f ? Distance(At(bot), to) / speed : 0.0f;
}

std::optional<MimironSector> const& BurstOf(Player* bot)
{
    return Once(ViewOf(bot).burst, [bot] { return ReadBurst(bot); });
}

bool InSector(Unit* vx001, std::optional<MimironSector> const& sector, Point at)
{
    return sector && std::fabs(Turn(Bearing(At(vx001), at) - sector->centre)) < sector->halfWidth;
}

uint32 CountNear(std::vector<Point> const& nodes, Point at, float radius)
{
    return static_cast<uint32>(std::ranges::count_if(nodes, [&](Point node) { return Within(node, at, radius); }));
}

bool AnyNear(std::vector<Point> const& nodes, Point at, float radius)
{
    return std::ranges::any_of(nodes, [&](Point node) { return Within(node, at, radius); });
}

std::optional<Point> ClosestTo(std::vector<Point> const& nodes, Point at, float within)
{
    std::optional<Point> closest;
    for (Point const node : nodes)
    {
        if (!Within(node, at, within))
            continue;

        within = Distance(node, at);
        closest = node;
    }

    return closest;
}

bool BurningAt(MimironFloor const& floor, Point at)
{
    return AnyNear(floor.flames, at, ULDUAR_MIMIRON_FLAMES_BURN_RADIUS);
}

bool FireSafe(MimironFloor const& floor, Point at) { return !AnyNear(floor.flames, at, ULDUAR_MIMIRON_FLAMES_RADIUS); }

bool BombSafe(MimironFloor const& floor, Point at)
{
    return !AnyNear(floor.bombs, at, ULDUAR_MIMIRON_FROST_BOMB_STAND_RADIUS);
}

bool MineSafe(MimironFloor const& floor, Point at) { return !AnyNear(floor.mines, at, ULDUAR_MIMIRON_MINE_CLEARANCE); }

bool RocketSafe(MimironFloor const& floor, Point at)
{
    return !AnyNear(floor.rockets, at, ULDUAR_MIMIRON_ROCKET_CLEARANCE);
}

bool ShockMelee(Player* bot) { return !ViewOf(bot).ranged && !PlayerbotAI::IsTank(bot); }

bool ShockSafe(MimironFloor const& floor, Point at)
{
    return !floor.shock || !Within(*floor.shock, at, floor.shockReach);
}

bool BlastSafe(Player* bot, MimironFloor const& floor, Point at)
{
    return std::ranges::none_of(floor.bombBots,
                                [&](MimironBombBot const& bombBot)
                                {
                                    return bombBot.victim != bot->GetGUID() &&
                                           Within(ClosestOnLeg(bombBot.centre, bombBot.reach, at), at,
                                                  ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE);
                                });
}

bool SprayedBy(Stance const& lane, Point at, float halfWidth)
{
    float const dx = at.x - lane.at.x;
    float const dy = at.y - lane.at.y;
    float const ahead = dx * std::cos(lane.facing) + dy * std::sin(lane.facing);
    float const side = dy * std::cos(lane.facing) - dx * std::sin(lane.facing);
    return ahead >= 0.0f && ahead < ULDUAR_MIMIRON_FIREBOT_SPRAY_LENGTH && std::fabs(side) < halfWidth;
}

bool InSpray(MimironFloor const& floor, Point at, float halfWidth)
{
    return std::ranges::any_of(floor.sprayLanes, [&](Stance const& lane) { return SprayedBy(lane, at, halfWidth); });
}

bool FireBotSafe(Player* bot, MimironFloor const& floor, Point at, float sirenRadius, float sprayHalfWidth)
{
    return !(AnyNear(floor.fireBots, at, sirenRadius) && SirenScreened(bot)) && !InSpray(floor, at, sprayHalfWidth);
}

bool Standable(Player* bot, MimironFloor const& floor, Point at)
{
    return MineSafe(floor, at) && RocketSafe(floor, at) && ShockSafe(floor, at) && BlastSafe(bot, floor, at) &&
           FireSafe(floor, at) && BombSafe(floor, at) &&
           FireBotSafe(bot, floor, at, ULDUAR_MIMIRON_FIREBOT_SIREN_STAND,
                       ULDUAR_MIMIRON_FIREBOT_SPRAY_STAND_HALF_WIDTH);
}

bool OnRoomFloor(Position const& at)
{
    return std::fabs(at.GetPositionZ() - ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ()) <= ULDUAR_MIMIRON_FLOOR_TOLERANCE;
}

uint32 LegHits(Point from, std::vector<Point> const& nodes, float radius, Point to)
{
    return static_cast<uint32>(
        std::ranges::count_if(nodes,
                              [&](Point node)
                              {
                                  return !Within(from, node, radius) &&
                                         Within(ClosestOnLeg(from, to, node), node, radius);
                              }));
}

bool LegFireSafe(Point from, MimironFloor const& floor, Point to)
{
    return LegHits(from, floor.flames, ULDUAR_MIMIRON_FLAMES_BURN_RADIUS, to) == 0;
}

bool LegMineSafe(Point from, MimironFloor const& floor, Point to)
{
    return LegHits(from, floor.mines, ULDUAR_MIMIRON_MINE_LEG_CLEARANCE, to) == 0;
}

bool LegRocketSafe(Point from, MimironFloor const& floor, Point to)
{
    return LegHits(from, floor.rockets, ULDUAR_MIMIRON_ROCKET_RUN_RADIUS, to) == 0;
}

bool LegBombSafe(Point from, MimironFloor const& floor, Point to)
{
    return std::ranges::none_of(floor.bombs,
                                [&](Point bomb)
                                {
                                    return Distance(bomb, ClosestOnLeg(from, to, bomb)) <
                                           std::min(Distance(bomb, from), ULDUAR_MIMIRON_FROST_BOMB_STAND_RADIUS);
                                });
}

MimironLegBurn LegBurn(Point from, MimironFloor const& floor, Point to)
{
    MimironLegBurn burn;
    float const length = Distance(from, to);
    if (length <= 0.0f)
        return burn;

    float const ux = (to.x - from.x) / length;
    float const uy = (to.y - from.y) / length;
    std::vector<std::pair<float, int>> ends;
    for (Point const node : floor.flames)
    {
        float const nx = node.x - from.x;
        float const ny = node.y - from.y;
        float const along = nx * ux + ny * uy;
        float const side = ny * ux - nx * uy;
        float const halfSq = ULDUAR_MIMIRON_FLAMES_BURN_RADIUS * ULDUAR_MIMIRON_FLAMES_BURN_RADIUS - side * side;
        if (halfSq <= 0.0f)
            continue;

        float const enter = std::max(along - std::sqrt(halfSq), 0.0f);
        float const leave = std::min(along + std::sqrt(halfSq), length);
        if (leave <= enter)
            continue;

        ends.emplace_back(enter, 1);
        ends.emplace_back(leave, -1);
    }

    // On a tie leaves sort before enters, so two burns that only touch don't count as stacked.
    std::ranges::sort(ends);

    int depth = 0;
    float openedAt = 0.0f;
    for (auto const& [at, step] : ends)
    {
        if (depth == 0 && step > 0)
            openedAt = at;

        depth += step;
        burn.overlap = std::max(burn.overlap, static_cast<uint32>(std::max(depth, 0)));
        if (depth == 0 && step < 0)
            burn.yards += at - openedAt;
    }

    return burn;
}

bool PathMineSafe(Player* bot, MimironFloor const& floor, Position const& to)
{
    Point const from = At(bot);
    Point const middle{0.5f * (from.x + to.GetPositionX()), 0.5f * (from.y + to.GetPositionY())};
    float const reach =
        0.5f * Distance(from, PointOf(to)) + ULDUAR_MIMIRON_MINE_LEG_CLEARANCE + ULDUAR_MIMIRON_PATH_BEND_PAD;
    if (!AnyNear(floor.mines, middle, reach))
        return true;

    PathGenerator path(bot);
    if (!path.CalculatePath(to.GetPositionX(), to.GetPositionY(), to.GetPositionZ()) ||
        (path.GetPathType() & PATHFIND_NOPATH) || path.GetPath().size() <= 2)
        return true;

    Movement::PointsArray const& points = path.GetPath();
    for (size_t i = 1; i < points.size(); ++i)
        if (!LegMineSafe({points[i - 1].x, points[i - 1].y}, floor, {points[i].x, points[i].y}))
            return false;

    return true;
}

std::optional<MimironBlast> BlastNear(Player* bot, float within)
{
    std::optional<MimironBlast> blast;
    float nearest = within;
    for (MimironBombBot const& bombBot : FloorOf(bot).bombBots)
    {
        if (bombBot.victim == bot->GetGUID())
        {
            if (PlayerbotAI::IsRangedDps(bot) || !Within(At(bot), bombBot.bomb, ULDUAR_MIMIRON_BOMB_BOT_RADIUS) ||
                IsBombTank(bot))
                continue;

            return MimironBlast{bombBot.bomb, true};
        }

        Point const from = ClosestOnLeg(bombBot.centre, bombBot.reach, At(bot));
        if (!Within(At(bot), from, nearest))
            continue;

        nearest = Distance(At(bot), from);
        blast = MimironBlast{from};
    }

    return blast;
}

float HolderRadius(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    if (!view.Phase1() || view.mkII->GetVictim() != bot)
        return 0.0f;

    float const spot = ULDUAR_MIMIRON_ROOM_CENTER.GetExactDist2d(ULDUAR_MIMIRON_PHASE1_TANK_SPOT) +
                       ULDUAR_MIMIRON_HOLDER_RADIUS_SLACK;
    return std::max(spot, bot->GetExactDist2d(ULDUAR_MIMIRON_ROOM_CENTER));
}

bool HolderSafe(float holderRadius, Point at)
{
    return holderRadius <= 0.0f || Distance(PointOf(ULDUAR_MIMIRON_ROOM_CENTER), at) <= holderRadius;
}
}
