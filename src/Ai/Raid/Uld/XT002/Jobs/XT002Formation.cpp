/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Formation.h"
#include "EncounterHelpers.h"
#include "RaidInstanceState.h"
#include "Timer.h"
#include "XT002Hazards.h"
#include "XT002Healing.h"
#include "XT002State.h"
#include "XT002Tanks.h"
#include "XT002Way.h"
#include <array>

namespace UldXT002
{
namespace
{
constexpr float WAY_BACK_STEP = 10.0f;
constexpr int WAY_BACK_TURN_DEG = 20;
constexpr int WAY_BACK_TURNS = 4;
constexpr float WAITING_RADIUS = 28.5f;
constexpr float WAITING_ROW_STEP = 3.0f;
constexpr std::array<float, 12> WAITING_BEARINGS = {162.0f, 192.0f, 156.0f, 198.0f, 150.0f, 204.0f,
                                                    144.0f, 210.0f, 138.0f, 216.0f, 132.0f, 126.0f};

struct Formation
{
    uint32 tick = 0;
    std::vector<Player*> ring;
    std::vector<Player*> hunters;
};

RaidInstanceState<Formation> formations;

Formation const& FormationOf(Player* bot)
{
    Formation& formation = formations.For(bot->GetInstanceId());
    if (formation.tick == WorldTick())
        return formation;

    formation = Formation();
    formation.tick = WorldTick();
    for (Player* member : Raiders(bot))
    {
        if (!member->IsInMap(bot) || !AiOf(member) || PlayerbotAI::IsTank(member))
            continue;

        if (PlayerbotAI::IsHeal(member))
            formation.ring.push_back(member);
        else if (PlayerbotAI::IsRangedDps(member))
            (member->getClass() == CLASS_HUNTER ? formation.hunters : formation.ring).push_back(member);
    }

    auto const byGuid = [](Player* member) { return member->GetGUID().GetRawValue(); };
    std::ranges::sort(formation.hunters, {}, byGuid);
    std::ranges::sort(formation.ring, {}, [&](Player* member)
                      { return std::pair(!PlayerbotAI::IsHeal(member), byGuid(member)); });
    return formation;
}

Point HunterSlot(size_t index)
{
    size_t const column = index % ULDUAR_XT002_HUNTER_ARC_SLOTS;
    size_t const row = index / ULDUAR_XT002_HUNTER_ARC_SLOTS;
    return Ahead(PointOf(ULDUAR_XT002_SPAWN),
                 Radians(ULDUAR_XT002_HUNTER_ARC_FIRST_BEARING_DEG - ULDUAR_XT002_HUNTER_ARC_BEARING_STEP_DEG * column),
                 ULDUAR_XT002_HUNTER_ARC_RADIUS + ULDUAR_XT002_HUNTER_ARC_ROW_STEP * row);
}

Point RingSlot(size_t slot, size_t total)
{
    Point const anchor = PointOf(ULDUAR_XT002_RANGED_SPOT);
    Point const middle{anchor.x, anchor.y + ULDUAR_XT002_RANGED_RING_OFFSET_Y};
    if (!slot)
        return middle;

    size_t const inner = std::min(ULDUAR_XT002_RANGED_RING_INNER_SLOTS, total - 1);
    bool const outside = slot > inner;
    float const place = outside ? static_cast<float>(slot - inner - 1) / (total - inner - 1)
                                : static_cast<float>(slot - 1) / inner;
    float const angle = Bearing(anchor, PointOf(ULDUAR_XT002_MAINTANK_SPOT)) + 2.0f * RAID_PI * place;
    return {
        middle.x + std::cos(angle) * (outside ? ULDUAR_XT002_RANGED_RING_OUTER_X : ULDUAR_XT002_RANGED_RING_INNER_X),
        middle.y + std::sin(angle) * (outside ? ULDUAR_XT002_RANGED_RING_OUTER_Y : ULDUAR_XT002_RANGED_RING_INNER_Y)};
}

std::optional<Position> DealSlot(Player* bot)
{
    Formation const& formation = FormationOf(bot);
    std::vector<Point> const puddles = HeartbreakPuddles(bot, bot);
    auto const dry = [&](Point at) { return Room(puddles, at) >= ULDUAR_XT002_VOID_ZONE_RADIUS; };

    bool const hunts = std::ranges::find(formation.hunters, bot) != formation.hunters.end();
    std::vector<Player*> const& peers = hunts ? formation.hunters : formation.ring;
    size_t const total = peers.size();
    size_t const index = std::ranges::find(peers, bot) - peers.begin();
    if (index == total)
        return std::nullopt;

    Point slot = hunts ? HunterSlot(index) : RingSlot(index, total);
    if (hunts)
    {
        if (!dry(slot))
            slot = HunterSlot(index + ULDUAR_XT002_HUNTER_ARC_SLOTS);
    }
    else
    {
        std::vector<Point> clear;
        for (size_t other = 0; other < total; ++other)
            if (Point const candidate = RingSlot(other, total); dry(candidate))
                clear.push_back(candidate);

        if (index < clear.size())
            slot = clear[index];
    }

    return EncounterHelpers::ValidateFloorPoint(
        bot, Position(slot.x, slot.y, ULDUAR_XT002_RANGED_SPOT.GetPositionZ()));
}

std::optional<Position> const& SlotOf(Player* bot)
{
    return Once(ViewOf(bot).slot, [bot] { return DealSlot(bot); });
}

float HomeLineDrift(Unit* xt002)
{
    Point const spot = PointOf(ULDUAR_XT002_MAINTANK_SPOT);
    return std::abs(std::remainder(Bearing(At(xt002), spot) - Bearing(PointOf(ULDUAR_XT002_SPAWN), spot),
                                   2.0f * RAID_PI));
}

std::vector<Position> HomePullPoints(Player* bot)
{
    Unit* xt002 = ViewOf(bot).xt002;
    Point const spawn = PointOf(ULDUAR_XT002_SPAWN);
    float const reach = CONTACT_DISTANCE + xt002->GetCombatReach() + bot->GetCombatReach();
    std::vector<Point> const puddles = HeartbreakPuddles(bot, bot);

    std::vector<Position> points;
    for (int step : {0, 1, -1, 2, -2})
    {
        Point const point = Ahead(
            spawn, Bearing(At(xt002), spawn) + Radians(step * ULDUAR_XT002_HOME_PULL_BEARING_STEP_DEG), reach);
        if (Room(puddles, point) >= ULDUAR_XT002_VOID_ZONE_RADIUS + ULDUAR_XT002_MAINTANK_SPOT_TOLERANCE)
            points.emplace_back(point.x, point.y, ULDUAR_XT002_SPAWN.GetPositionZ());
    }
    return points;
}

bool OnTankStand(Player* bot, Position const& stand)
{
    return bot->GetExactDist(stand) <= ULDUAR_XT002_MAINTANK_SPOT_TOLERANCE;
}

bool OffSlot(Player* bot)
{
    std::optional<Position> const& slot = SlotOf(bot);
    return slot && bot->GetExactDist(*slot) > ULDUAR_XT002_RANGED_SPOT_TOLERANCE;
}

bool OffTankStand(Player* bot, bool homeWalk)
{
    Unit* victim = ViewOf(bot).xt002->GetVictim();
    if (victim ? victim != bot : TankRolesOf(bot).holder != bot)
        return false;

    std::vector<Position> const stands =
        homeWalk ? HomePullPoints(bot) : std::vector<Position>{ULDUAR_XT002_MAINTANK_SPOT};
    return std::ranges::none_of(stands, [bot](Position const& stand) { return OnTankStand(bot, stand); });
}

bool CutOffFromXT002(Player* bot)
{
    XT002View const& view = ViewOf(bot);
    return view.engaged && view.melee && !CurrentTargetOf(bot) && !bot->IsWithinLOSInMap(view.xt002);
}

std::vector<Position> WaysBackToXT002(Player* bot)
{
    Unit* xt002 = ViewOf(bot).xt002;
    Point const from = At(bot);
    std::vector<Point> const puddles = Puddles(bot, bot);

    std::vector<std::pair<std::pair<float, int>, Position>> ways;
    auto const offer = [&](Point to, int detour)
    {
        float const room = LaneRoom(puddles, from, to, ULDUAR_XT002_BOMB_CELL_PREFERRED_CLEARANCE);
        ways.push_back({{-room, detour}, Position(to.x, to.y, xt002->GetPositionZ())});
    };

    offer(Ahead(At(xt002), Bearing(At(xt002), from), MeleeStandReach(bot, xt002)), 0);
    for (int turn = -WAY_BACK_TURNS; turn <= WAY_BACK_TURNS; ++turn)
        offer(Ahead(from, Bearing(from, At(xt002)) + Radians(turn * WAY_BACK_TURN_DEG), WAY_BACK_STEP),
              1 + std::abs(turn));

    return BestFirst(std::move(ways));
}

bool WalkBackToXT002(RaidWalkAction& walker, Player* bot)
{
    return !bot->isMoving() && walker.Take(WaysBackToXT002(bot), ULDUAR_XT002_MOVE_CANDIDATE_ATTEMPTS);
}
}

std::vector<Point> OtherSlots(Player* bot)
{
    Formation const& formation = FormationOf(bot);
    std::vector<Point> slots;
    for (size_t i = 0; i < formation.ring.size(); ++i)
        if (formation.ring[i] != bot)
            slots.push_back(RingSlot(i, formation.ring.size()));

    for (size_t i = 0; i < formation.hunters.size(); ++i)
        if (formation.hunters[i] != bot)
            slots.push_back(HunterSlot(i));

    return slots;
}

std::optional<Position> XT002WaitingSpot(PlayerbotAI* botAI, Creature* /*xt002*/)
{
    Player* bot = botAI->GetBot();
    Formation const& formation = FormationOf(bot);
    if (auto const hunter = std::ranges::find(formation.hunters, bot); hunter != formation.hunters.end())
    {
        Point const slot = HunterSlot(hunter - formation.hunters.begin());
        return Position(slot.x, slot.y, ULDUAR_XT002_WALK_STOP.GetPositionZ());
    }

    auto const found = std::ranges::find(formation.ring, bot);
    if (found == formation.ring.end())
        return std::nullopt;

    size_t const index = found - formation.ring.begin();
    size_t const row = index / WAITING_BEARINGS.size();
    size_t const seat = index % WAITING_BEARINGS.size();
    float const bearing = WAITING_BEARINGS[row ? WAITING_BEARINGS.size() - 1 - seat : seat];
    Point const place = Ahead(PointOf(ULDUAR_XT002_WALK_STOP), Radians(bearing),
                              WAITING_RADIUS + WAITING_ROW_STEP * static_cast<float>(row));
    return Position(place.x, place.y, ULDUAR_XT002_WALK_STOP.GetPositionZ());
}

bool HomeWalkDue(Player* bot)
{
    XT002View& view = ViewOf(bot);
    return Once(view.homeWalk,
                [&]
                {
                    bool const walking = Latched(bot, &XT002State::homeWalk);
                    float const limit = walking ? ULDUAR_XT002_HOME_SETTLED_DEG : ULDUAR_XT002_HOME_DRIFT_DEG;
                    bool const due = bot->IsAlive() && view.engaged && !Submerged(view.xt002) &&
                                     view.xt002->GetVictim() == bot &&
                                     (walking || OnTankStand(bot, ULDUAR_XT002_MAINTANK_SPOT)) &&
                                     HomeLineDrift(view.xt002) > Radians(limit);
                    return Relatch(bot, &XT002State::homeWalk, due);
                });
}

bool StandWalkDue(Player* bot)
{
    XT002View const& view = ViewOf(bot);
    bool const homeWalk = view.tank && HomeWalkDue(bot);
    if (!view.engaged || view.Carrying())
        return false;

    bool const due = CutOffFromXT002(bot) || BehindPuddles(bot) ||
                     (view.tank ? OffTankStand(bot, homeWalk)
                                : (view.rangedDps || view.heal) && !SentToCarrier(bot) && OffSlot(bot));
    return due && !(HazardDodgeDue(bot) && InsideHazard(bot));
}

bool WalkToStand(RaidWalkAction& walker, Player* bot)
{
    if (CutOffFromXT002(bot))
        return WalkBackToXT002(walker, bot);

    if (BehindPuddles(bot))
        return WalkBackToTarget(walker, bot);

    if (!ViewOf(bot).tank)
        return OffSlot(bot) && WalkAroundPuddles(walker, bot, *SlotOf(bot));

    uint32 const now = getMSTime();
    uint32& refusedMs = MineOf(bot).homePullRefusedMs;
    if (HomeWalkDue(bot) && (!refusedMs || getMSTimeDiff(refusedMs, now) >= ULDUAR_XT002_HOME_PULL_RETRY_MS))
    {
        MoveOutcome const outcome = walker.TakeFirst(HomePullPoints(bot), ULDUAR_XT002_MOVE_CANDIDATE_ATTEMPTS);
        refusedMs = outcome == MoveOutcome::NoPath ? now : 0;
        if (outcome != MoveOutcome::NoPath)
            return outcome == MoveOutcome::Issued;
    }

    return !OnTankStand(bot, ULDUAR_XT002_MAINTANK_SPOT) &&
           WalkAroundPuddles(walker, bot, ULDUAR_XT002_MAINTANK_SPOT);
}
}
