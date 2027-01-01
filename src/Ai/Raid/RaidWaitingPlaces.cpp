/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RaidWaitingPlaces.h"
#include "CellImpl.h"
#include "Creature.h"
#include "CreatureGroups.h"
#include "EncounterHelpers.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Group.h"
#include "Map.h"
#include "MoveSpline.h"
#include "ObjectAccessor.h"
#include "PathGenerator.h"
#include "PetDefines.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidInstanceState.h"
#include "RaidWaitingGeometry.h"
#include "ReadyCheckAction.h"
#include "Timer.h"
#include "WaypointMgr.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <utility>

using namespace RaidWaitingGeometry;

namespace
{
constexpr float AGGRO_MARGIN = 3.0f;
constexpr float PET_MARGIN = 1.0f;
constexpr float ARMY_SPREAD = 15.0f;
constexpr float ARMY_MARGIN = 2.0f;
constexpr float CAST_RANGE = 29.0f;
constexpr float FARTHEST_CASTER = 43.0f;
constexpr float PARK = 1.0f;
constexpr float UNPARK = 2.5f;
constexpr float SPOT_MOVED = 1.0f;
constexpr float SEAT_TAKEN = 1.5f;
constexpr float FLOOR_STEP = 5.0f;
constexpr float FLOOR_DROP = 8.0f;
constexpr float EYE_HEIGHT = 2.0f;
constexpr float PATH_SLACK = 0.5f;
constexpr float LEAVE_SLACK = 15.0f;
constexpr float AREA_HEIGHT = 10.0f;
constexpr float ENEMY_CLEARANCE = 25.0f;
constexpr float SELECTED_BOSS_RANGE = 60.0f;
constexpr float ROUTE_SEARCH = 250.0f;
constexpr uint32 STOP_MARGIN_MS = 2000;
constexpr uint32 STEP_BACK_MARGIN_MS = RaidPrePullSchedule::EXPIRE_AFTER_ZERO_MS + 3000;
constexpr int32 TANKS_STEP_UP_MS = 1000;
constexpr std::size_t SEATS_TRIED = 30;
constexpr uint8 PATHS_TRIED = 4;
constexpr uint32 SAME_CHECK_MS = 5000;
constexpr uint32 LATE_HEARD_MS = 30000;
constexpr uint32 LOOK_AGAIN_MS = 1000;
constexpr uint8 LOOK_DOUBLINGS = 2;
constexpr uint32 BLOCKED_REPLY_MS = 5000;
constexpr uint32 REPLY_BY_MS = 25000;

enum class PlaceState : uint8
{
    Unset,
    Walking,
    Parked,
    Blocked
};

std::vector<Point> const NO_ROUTE;

struct WaitingBot
{
    PlaceState state = PlaceState::Unset;
    Position place;
    Position leg;
    bool legSet = false;
    bool steppedUp = false;
    bool fallsBack = false;
    bool owesReply = false;
    std::optional<Position> wanted;
    uint32 lookedMs = 0;
    uint8 failedLooks = 0;
    uint32 blockedMs = 0;
};

struct WaitingState
{
    bool memoValid = false;
    uint32 memoMs = 0;

    bool open = false;
    RaidWaitingBoss row;
    ObjectGuid boss;
    GuidSet company;
    ObjectGuid caller;
    float facing = 0.0f;
    std::unordered_map<ObjectGuid, WaitingBot> bots;

    std::vector<Point> route;
    uint32 stopLastsMs = 0;
    bool seenAway = false;
    uint32 stoppedMs = 0;

    uint32 check = 0;
    uint32 askedMs = 0;
    ObjectGuid asker;
    std::unordered_map<ObjectGuid, uint32> heard;
};

RaidInstanceState<WaitingState> states;
std::unordered_map<uint32, RaidWaitingBosses> raidBosses;

RaidWaitingBosses const& BossesOf(uint32 mapId)
{
    static RaidWaitingBosses const none;
    auto const own = raidBosses.find(mapId);
    return own != raidBosses.end() ? own->second : none;
}

Point At(Position const& position) { return {position.GetPositionX(), position.GetPositionY()}; }

bool Placed(WaitingBot const& record)
{
    return record.state == PlaceState::Walking || record.state == PlaceState::Parked;
}

bool IsIdle(Creature* boss) { return boss && boss->IsAlive() && !boss->IsInCombat() && !boss->IsInEvadeMode(); }

float WanderOf(Creature* boss)
{
    return boss->GetDefaultMovementType() == RANDOM_MOTION_TYPE ? boss->GetWanderDistance() : 0.0f;
}

Position CentreOf(RaidWaitingBoss const& row, Creature* boss)
{
    if (row.stop)
        return *row.stop;

    return WanderOf(boss) > 0.0f ? boss->GetHomePosition() : boss->GetPosition();
}

bool IsInArea(Player* player, Creature* boss, RaidWaitingBoss const& row, float slack)
{
    Position const centre = CentreOf(row, boss);
    return player->GetExactDist2d(centre) <= row.leaderRange + slack &&
           std::fabs(player->GetPositionZ() - centre.GetPositionZ()) <= AREA_HEIGHT + slack;
}

struct LivingEnemy
{
    Player* viewer;
    Creature* boss;
    GuidSet const& company;
    Position centre;
    float radius;

    bool operator()(Unit* unit) const
    {
        Creature* enemy = unit->ToCreature();
        return enemy && enemy != boss && !company.count(enemy->GetGUID()) && enemy->IsAlive() &&
               !enemy->IsCritter() && !enemy->IsTrigger() &&
               enemy->GetExactDist2d(centre) <= radius &&
               std::fabs(enemy->GetPositionZ() - centre.GetPositionZ()) <= AREA_HEIGHT &&
               !enemy->HasReactState(REACT_PASSIVE) && enemy->IsHostileTo(viewer) &&
               viewer->IsValidAttackTarget(enemy);
    }
};

bool EnemyNear(Player* viewer, Creature* boss, GuidSet const& company, Position const& centre)
{
    Unit* found = nullptr;
    LivingEnemy check{viewer, boss, company, centre, ENEMY_CLEARANCE};
    Acore::UnitSearcher<LivingEnemy> searcher(viewer, found, check);
    Cell::VisitObjects(centre.GetPositionX(), centre.GetPositionY(), viewer->GetMap(), searcher, ENEMY_CLEARANCE);
    return found != nullptr;
}

bool StandsStill(Creature* boss)
{
    MovementGeneratorType const type = boss->GetMotionMaster()->GetCurrentMovementGeneratorType();
    return type == IDLE_MOTION_TYPE || type == RANDOM_MOTION_TYPE;
}

std::vector<Unit*> CompanyOf(Player* viewer, Creature* boss, Position const& centre)
{
    std::vector<Unit*> company;
    GuidSet const none;
    LivingEnemy check{viewer, boss, none, centre, ENEMY_CLEARANCE};
    Acore::UnitListSearcher<LivingEnemy> searcher(viewer, company, check);
    Cell::VisitObjects(centre.GetPositionX(), centre.GetPositionY(), viewer->GetMap(), searcher, ENEMY_CLEARANCE);
    std::erase_if(company, [](Unit* member) { return !StandsStill(member->ToCreature()); });
    return company;
}

bool ReadRoute(WaitingState& state, Creature* boss, RaidWaitingBoss const& row)
{
    state.route.clear();
    state.stopLastsMs = 0;
    WaypointPath const* path = sWaypointMgr->GetPath(boss->GetWaypointPath());
    if (!path)
        return false;

    for (WaypointNode const& node : path->Nodes)
    {
        state.route.push_back({node.X, node.Y});
        if (row.stop->GetExactDist2d(node.X, node.Y) <= AT_STOP)
            state.stopLastsMs = std::max(state.stopLastsMs, node.Delay);
    }

    return row.neverStops || state.stopLastsMs > 0;
}

void WatchStop(WaitingState& state, Creature* boss)
{
    if (!state.row.stop || state.row.neverStops)
        return;

    if (boss->GetExactDist2d(*state.row.stop) > AT_STOP || !boss->movespline->Finalized())
    {
        state.seenAway = true;
        state.stoppedMs = 0;
    }
    else if (state.seenAway && !state.stoppedMs)
        state.stoppedMs = state.memoMs;
}

struct Found
{
    RaidWaitingBoss row;
    Creature* boss = nullptr;
};

bool HasOwnRow(Creature* boss)
{
    return std::ranges::any_of(BossesOf(boss->GetMapId()),
                               [boss](RaidWaitingBoss const& row) { return row.entry == boss->GetEntry(); });
}

Found SelectedBoss(Player* leader, Creature* selected)
{
    if (!IsIdle(selected) || (!selected->isWorldBoss() && !selected->IsDungeonBoss()) || HasOwnRow(selected) ||
        !StandsStill(selected) || selected->HasReactState(REACT_PASSIVE) || !selected->IsHostileTo(leader) ||
        !leader->IsValidAttackTarget(selected))
        return {};

    RaidWaitingBoss const row{.entry = selected->GetEntry(),
                              .leaderRange = SELECTED_BOSS_RANGE,
                              .stepsOff = RaidPrePullSchedule::StepBit(RaidPrePullSchedule::Step::Totems),
                              .company = true};
    return IsInArea(leader, selected, row, 0.0f) ? Found{row, selected} : Found{};
}

Found FindBossNear(Player* leader, bool ownPlaceOnly)
{
    Unit* target = leader->GetSelectedUnit();
    Creature* selected = target ? target->ToCreature() : nullptr;
    Found nearest;
    for (RaidWaitingBoss const& row : BossesOf(leader->GetMapId()))
    {
        if (row.noCountdown || (ownPlaceOnly && !row.ownPlaceReady))
            continue;

        Creature* boss =
            leader->FindNearestCreature(row.entry, row.leaderRange + (row.stop ? ROUTE_SEARCH : 0.0f));
        if (!IsIdle(boss) || !IsInArea(leader, boss, row, 0.0f))
            continue;

        if (boss == selected || (row.company && selected && selected->GetExactDist2d(boss) <= ENEMY_CLEARANCE))
            return {row, boss};

        if (!nearest.boss || leader->GetExactDist2d(boss) < leader->GetExactDist2d(nearest.boss))
            nearest = {row, boss};
    }

    Found const chosen = ownPlaceOnly ? Found{} : SelectedBoss(leader, selected);
    return chosen.boss ? chosen : nearest;
}

KeepOut KeepOutOf(RaidWaitingBoss const& row, Player* bot, Creature* boss)
{
    return {At(CentreOf(row, boss)), RaidWaitingPathClearance(boss, bot) + WanderOf(boss) + row.packRadius};
}

float CastRadius(Player* bot, Creature* boss)
{
    return std::min(CAST_RANGE + boss->GetCombatReach() + bot->GetCombatReach(), FARTHEST_CASTER);
}

Point SeatPlace(RaidWaitingBoss const& row, bool steppedUp, KeepOut const& keepOut, float facing, float castRadius,
                Seat seat, std::size_t index)
{
    return row.block && !steppedUp ? BlockPlace(At(*row.block), facing, seat, index)
                                   : DefaultPlace(keepOut, facing, castRadius, seat, index);
}

bool IsCleared(Player* leader, RaidWaitingBoss const& row, Creature* boss, float facing, GuidSet const& company,
               std::vector<Point> const& route)
{
    Position const centre = CentreOf(row, boss);
    KeepOut const keepOut = CoverRouteAhead(KeepOutOf(row, leader, boss), facing, route);
    float const castRadius = CastRadius(leader, boss);
    if ((row.roomReady && !row.roomReady(boss)) || EnemyNear(leader, boss, company, centre))
        return false;

    for (std::size_t const seat : {std::size_t{0}, CASTERS_PER_ROW - 2, CASTERS_PER_ROW - 1})
    {
        Point const place = SeatPlace(row, false, keepOut, facing, castRadius, Seat::Caster, seat);
        if (EnemyNear(leader, boss, company, Position(place.x, place.y, centre.GetPositionZ())))
            return false;
    }

    return true;
}

bool OpenNear(Player* leader, bool ownPlaceOnly)
{
    if (!leader || !leader->IsInWorld() || !IsRaidPrePullOn(leader->GetInstanceId()) ||
        RaidPrePullConfigFor(leader->GetMapId()) != &RAID_WAITING_PRE_PULL)
        return false;

    Found const found = FindBossNear(leader, ownPlaceOnly);
    if (!found.boss)
        return false;

    Position const centre = CentreOf(found.row, found.boss);
    float const facing = found.row.facing.value_or(Bearing(At(centre), At(*leader)));
    GuidSet company;
    std::vector<Point> companyAt;
    if (found.row.company)
        for (Unit* member : CompanyOf(leader, found.boss, centre))
        {
            company.insert(member->GetGUID());
            companyAt.push_back(At(*member));
        }

    if (found.row.packRadius > 0.0f && found.boss->GetFormation())
        for (auto const& [member, place] : found.boss->GetFormation()->GetMembers())
            company.insert(member->GetGUID());

    for (Position const& stop : found.row.companyStops)
        companyAt.push_back(At(stop));

    std::vector<Point> const companyRoute = CompanyRoute(At(centre), companyAt);
    if (!found.row.ownPlaceReady && !IsCleared(leader, found.row, found.boss, facing, company, companyRoute))
        return false;

    WaitingState& state = states.For(leader->GetInstanceId());
    if (!state.open || state.boss != found.boss->GetGUID())
    {
        state.open = false;
        state.bots.clear();
        state.route.clear();
        state.seenAway = false;
        state.stoppedMs = 0;
        if (found.row.stop && !ReadRoute(state, found.boss, found.row))
            return false;
    }

    if (found.row.company)
        state.route = companyRoute;

    state.open = true;
    state.row = found.row;
    state.boss = found.boss->GetGUID();
    state.company = company;
    state.caller = leader->GetGUID();
    state.facing = facing;
    return true;
}

bool LeaderLeft(Player* bot, WaitingState const& state, Creature* boss)
{
    Player* caller = ObjectAccessor::GetPlayer(*bot, state.caller);
    return !caller || !IsInArea(caller, boss, state.row, LEAVE_SLACK);
}

WaitingState* OpenState(Player* bot)
{
    uint32 const instanceId = bot ? bot->GetInstanceId() : 0;
    if (!IsRaidPrePullOn(instanceId) || !bot->IsInWorld())
        return nullptr;

    WaitingState* state = states.Find(instanceId);
    if (!state || !state->open)
        return nullptr;

    uint32 const now = getMSTime();
    if (state->memoValid && state->memoMs == now)
        return state;

    state->memoValid = true;
    state->memoMs = now;
    Creature* boss = ObjectAccessor::GetCreature(*bot, state->boss);
    if (!IsIdle(boss) || (!GetRaidPrePullClock(bot) && LeaderLeft(bot, *state, boss)))
        state->open = false;

    if (!state->open)
        return nullptr;

    WatchStop(*state, boss);
    return state;
}

bool IsPathClear(Player* bot, Point leg, float z, KeepOut keepOut, std::vector<Point> const& route)
{
    PathGenerator path(bot);
    if (!path.CalculatePath(leg.x, leg.y, z) ||
        (path.GetPathType() & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_SHORT | PATHFIND_SHORTCUT)))
        return false;

    Point from = At(*bot);
    float const routeKeepOut = std::min(keepOut.radius, RouteGap(from, from, route)) - PATH_SLACK;
    keepOut.radius = std::min(keepOut.radius, Distance(from, keepOut.centre)) - PATH_SLACK;
    for (G3D::Vector3 const& point : path.GetPath())
    {
        if (!LegClear(from, {point.x, point.y}, keepOut) || RouteGap(from, {point.x, point.y}, route) < routeKeepOut)
            return false;

        from = {point.x, point.y};
    }

    return true;
}

float FloorNear(Player* bot, Position const& centre, Point point)
{
    for (float const above : {0.0f, FLOOR_STEP})
    {
        float const z = bot->GetMapWaterOrGroundLevel(point.x, point.y, centre.GetPositionZ() + above);
        if (z >= centre.GetPositionZ() - FLOOR_DROP && z <= centre.GetPositionZ() + FLOOR_STEP)
            return z;
    }

    return INVALID_HEIGHT;
}

std::optional<Position> Grounded(Player* bot, Position const& centre, Point point)
{
    float const z = FloorNear(bot, centre, point);
    if (z <= INVALID_HEIGHT)
        return std::nullopt;

    LiquidStatus const liquid =
        bot->GetMap()
            ->GetLiquidData(bot->GetPhaseMask(), point.x, point.y, z, bot->GetCollisionHeight(), {})
            .Status;
    if (liquid != LIQUID_MAP_NO_WATER && liquid != LIQUID_MAP_ABOVE_WATER)
        return std::nullopt;

    return Position(point.x, point.y, z);
}

bool IsInSight(Player* bot, Position const& from, Position const& to)
{
    return bot->GetMap()->isInLineOfSight(from.GetPositionX(), from.GetPositionY(), from.GetPositionZ() + EYE_HEIGHT,
                                          to.GetPositionX(), to.GetPositionY(), to.GetPositionZ() + EYE_HEIGHT,
                                          bot->GetPhaseMask(), LINEOFSIGHT_ALL_CHECKS,
                                          VMAP::ModelIgnoreFlags::Nothing);
}

std::vector<Point> const& RouteNow(WaitingState const& state, WaitingBot const& record)
{
    return record.steppedUp ? NO_ROUTE : state.route;
}

bool SetLeg(Player* bot, WaitingState const& state, WaitingBot& record, KeepOut const& keepOut)
{
    Point const from = At(*bot);
    Point const next = NextLeg(from, At(record.place), keepOut);
    float const ground = bot->GetMapWaterOrGroundLevel(next.x, next.y, bot->GetPositionZ());
    float const z = ground > INVALID_HEIGHT ? ground : record.place.GetPositionZ();
    record.leg = Position(next.x, next.y, z);
    record.legSet = IsPathClear(bot, next, z, keepOut, record.fallsBack ? NO_ROUTE : RouteNow(state, record));
    return record.legSet;
}

bool TakePlace(Player* bot, Creature* boss, WaitingState const& state, WaitingBot& record, Point point,
               KeepOut const& keepOut, bool inSight, uint8& paths)
{
    Position const centre = CentreOf(state.row, boss);
    std::optional<Position> const place = Grounded(bot, centre, point);
    if (!place || RouteGap(point, point, RouteNow(state, record)) < keepOut.radius ||
        (inSight && !IsInSight(bot, centre, *place)))
        return false;

    ++paths;
    if (EnemyNear(bot, boss, state.company, *place))
        return false;

    record.place = *place;
    if (Distance(At(*bot), point) > PARK && !SetLeg(bot, state, record, keepOut))
        return false;

    record.state = PlaceState::Walking;
    return true;
}

bool IsTaken(WaitingState const& state, Player* bot, Point point)
{
    return std::any_of(state.bots.begin(), state.bots.end(),
                       [&](auto const& other)
                       {
                           return other.first != bot->GetGUID() && Placed(other.second) &&
                                  Distance(At(other.second.place), point) < SEAT_TAKEN;
                       });
}

Seat SeatOf(Player* bot)
{
    return PlayerbotAI::IsTank(bot)                                 ? Seat::Tank
           : PlayerbotAI::IsHeal(bot) || PlayerbotAI::IsRanged(bot) ? Seat::Caster
                                                                    : Seat::Melee;
}

bool StepsBackForArmy(Player* bot, RaidWaitingBoss const& row)
{
    return RaidWaitsWithArmy(bot) && !(row.stepsOff & RaidPrePullSchedule::StepBit(RaidPrePullSchedule::Step::Army));
}

bool IsPullingBot(Player* tank) { return tank && GET_PLAYERBOT_AI(tank) && !IsSelfBot(tank); }

Player* PullerOf(WaitingState const& state, Player* bot)
{
    Player* tank = EncounterHelpers::GetGroupMainTank(bot);
    Player* own = state.row.puller && IsPullingBot(tank) ? state.row.puller(bot) : nullptr;
    return own ? own : tank;
}

void Look(PlayerbotAI* botAI, WaitingState const& state, WaitingBot& record, Creature* boss,
          std::optional<Position> const& wanted)
{
    Player* bot = botAI->GetBot();
    KeepOut const keepOut = KeepOutOf(state.row, bot, boss);
    uint8 paths = 0;
    record.state = PlaceState::Unset;
    record.legSet = false;
    record.wanted = wanted;
    if (wanted &&
        TakePlace(bot, boss, state, record, PlaceOnWay(At(*bot), At(*wanted), keepOut), keepOut,
                  state.row.openingInSight, paths))
        return;

    bool const stepsBack = StepsBackForArmy(bot, state.row);
    Seat const seat = stepsBack ? Seat::Army : SeatOf(bot);
    std::vector<Point> const& route = RouteNow(state, record);
    KeepOut const seatsKeepOut = CoverRouteAhead(keepOut, state.facing, route);
    float const armyClearance = RaidWaitingArmyClearance(boss, bot) + WanderOf(boss);
    float const companyAhead = state.row.company ? seatsKeepOut.radius - keepOut.radius : 0.0f;
    float const routeGap = stepsBack && (state.row.company || state.row.block) ? armyClearance : 0.0f;
    float const castRadius = stepsBack ? armyClearance + ARMY_MARGIN + companyAhead : CastRadius(bot, boss);
    bool const keepsFront = seat == Seat::Tank && PullerOf(state, bot) != bot;
    for (std::size_t i = keepsFront ? 1 : 0; i < SEATS_TRIED && paths < PATHS_TRIED; ++i)
    {
        Point const point = SeatPlace(state.row, record.steppedUp, seatsKeepOut, state.facing, castRadius, seat, i);
        if (!IsTaken(state, bot, point) && RouteGap(point, point, route) >= routeGap &&
            TakePlace(bot, boss, state, record, point, keepOut, true, paths))
            return;
    }

    record.state = PlaceState::Blocked;
}

void Reply(Player* bot, WaitingState const& state, WaitingBot& record)
{
    bool const parked = record.state == PlaceState::Parked;
    bool const late = getMSTimeDiff(state.askedMs, state.memoMs) >= REPLY_BY_MS;
    bool const stuck = record.blockedMs && getMSTimeDiff(record.blockedMs, state.memoMs) >= BLOCKED_REPLY_MS;
    if (!record.owesReply || (!parked && !late && !stuck))
        return;

    record.owesReply = false;
    SendReadyCheckReply(bot, parked);
}

bool RunsAlong(Player* bot, Player* tank) { return tank != bot && IsPullingBot(tank) && PlayerbotAI::IsTank(bot); }

bool RunsAtZero(WaitingState const& state, Player* bot)
{
    std::optional<RaidPrePullClock> const clock = GetRaidPrePullClock(bot);
    if (!clock || state.row.tanksStay || (state.row.stepsUp && clock->untilZeroMs > TANKS_STEP_UP_MS) ||
        (state.row.zeroAtStop && clock->untilZeroMs > RaidPrePullSchedule::REST_ENDS_MS))
        return false;

    Player* tank = PullerOf(state, bot);
    return tank == bot || RunsAlong(bot, tank);
}

WaitingBot const* HeldRecord(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    WaitingState const* state = bot->IsInCombat() ? nullptr : OpenState(bot);
    if (!state || state->row.ownPlaceReady)
        return nullptr;

    auto const found = state->bots.find(bot->GetGUID());
    return found != state->bots.end() && Placed(found->second) ? &found->second : nullptr;
}

float CompanyNoticesAhead(Player* bot, WaitingState const& state)
{
    Creature* boss = ObjectAccessor::GetCreature(*bot, state.boss);
    if (!boss)
        return 0.0f;

    std::vector<Point> company;
    for (ObjectGuid const& guid : state.company)
        if (Creature* member = ObjectAccessor::GetCreature(*bot, guid); member && member->IsAlive())
            company.push_back(At(*member));

    return NoticedAhead(At(*bot), {At(*boss), boss->GetAggroRange(bot)}, company);
}

RaidPrePullArrival ScriptArrival(PlayerbotAI* botAI)
{
    RaidPrePullArrival arrival;
    for (RaidWaitingBoss const& row : BossesOf(botAI->GetBot()->GetMapId()))
    {
        arrival.scriptZeroMs = row.scriptZeroMs ? row.scriptZeroMs(botAI) : std::nullopt;
        if (!arrival.scriptZeroMs)
            continue;

        arrival.id = row.entry;
        arrival.scriptStarts = true;
        break;
    }

    return arrival;
}

RaidPrePullJob ScriptJob(PlayerbotAI* botAI, uint32 arrival)
{
    RaidPrePullJob job;
    for (RaidWaitingBoss const& row : BossesOf(botAI->GetBot()->GetMapId()))
    {
        if (row.entry != arrival || !row.scriptJob)
            continue;

        job.ready = true;
        job.stepsOff = row.stepsOff;
        row.scriptJob(botAI, job);
        break;
    }

    return job;
}

RaidPrePullArrival WaitingArrival(PlayerbotAI* botAI)
{
    WaitingState const* state = OpenState(botAI->GetBot());
    if (!state)
        return ScriptArrival(botAI);

    RaidPrePullArrival arrival;
    arrival.id = state->row.entry;
    return arrival;
}

RaidPrePullJob WaitingJob(PlayerbotAI* botAI, uint32 arrival, ObjectGuid /*selected*/)
{
    Player* bot = botAI->GetBot();
    WaitingState const* state = OpenState(bot);
    if (!state || state->row.entry != arrival)
        return ScriptJob(botAI, arrival);

    RaidPrePullJob job;
    job.boss = state->boss;
    job.stepsOff = state->row.stepsOff;
    job.tankWalkHeld = state->row.tankWalkHeld;
    if (state->row.zeroAtStop)
        job.bossAtZero = state->row.stop;

    if (Player* tank = PullerOf(*state, bot))
    {
        job.tank = tank->GetGUID();
        job.takesBoss = tank == bot;
        job.runsAlong = !state->row.tanksStay && RunsAlong(bot, tank);
        job.pullsFromPlace = state->row.tanksStay;
    }

    bool const counting = GetRaidPrePullClock(bot).has_value();
    if (counting && (job.takesBoss || job.runsAlong))
    {
        job.ready = true;
        job.noticedAheadYd = CompanyNoticesAhead(bot, *state);
        return job;
    }

    if (state->row.ownPlaceReady)
    {
        job.ready = counting || state->row.ownPlaceReady(botAI);
        return job;
    }

    auto const found = state->bots.find(bot->GetGUID());
    job.ready = found != state->bots.end() &&
                (counting ? Placed(found->second) : found->second.state == PlaceState::Parked);
    return job;
}

std::optional<uint32> WaitingWalksOff(Player* leader, uint32 seconds)
{
    WaitingState const* state = OpenState(leader);
    if (!state || !state->row.stop || state->row.neverStops)
        return std::nullopt;

    uint32 const zeroMs = getMSTimeDiff(state->stoppedMs, state->memoMs) + seconds * IN_MILLISECONDS;
    uint32 const marginMs = state->row.stepsUp ? STEP_BACK_MARGIN_MS : STOP_MARGIN_MS;
    if (state->stoppedMs && zeroMs + marginMs <= state->stopLastsMs)
        return std::nullopt;

    return state->stopLastsMs / IN_MILLISECONDS;
}

std::optional<uint32> WaitingZeroInMs(Player* player, uint32 atLeastMs)
{
    WaitingState const* state = OpenState(player);
    Creature* boss = state && state->row.zeroAtStop ? ObjectAccessor::GetCreature(*player, state->boss) : nullptr;
    WaypointPath const* path = boss ? sWaypointMgr->GetPath(boss->GetWaypointPath()) : nullptr;
    float const speed = boss ? boss->GetSpeed(MOVE_WALK) : 0.0f;
    if (!path || speed <= 0.0f)
        return std::nullopt;

    auto const passed = std::ranges::find(path->Nodes, boss->GetCurrentWaypointInfo().first, &WaypointNode::Id);
    std::size_t const next = passed == path->Nodes.end() ? 0 : passed - path->Nodes.begin() + 1;
    std::optional<float> const yards = YardsToStop(At(*boss), state->route, next, At(*state->row.stop),
                                                   static_cast<float>(atLeastMs) / IN_MILLISECONDS * speed);
    if (!yards)
        return std::nullopt;

    return static_cast<uint32>(*yards / speed * IN_MILLISECONDS);
}
}  // namespace

RaidPrePullConfig const RAID_WAITING_PRE_PULL{.mapId = 0,
                                              .arrival = &WaitingArrival,
                                              .job = &WaitingJob,
                                              .walksOff = &WaitingWalksOff,
                                              .zeroInMs = &WaitingZeroInMs};

void RegisterRaidWaitingBosses(uint32 mapId, RaidWaitingBosses const& bosses)
{
    raidBosses.insert_or_assign(mapId, bosses);
}

float RaidWaitingClearance(Creature* boss, Player* bot)
{
    return boss->GetAggroRange(bot) + boss->m_CombatDistance + AGGRO_MARGIN;
}

float RaidWaitingPathClearance(Creature* boss, Player* bot)
{
    float clearance = RaidWaitingClearance(boss, bot);
    for (Unit* minion : bot->m_Controlled)
    {
        if (!minion || !minion->IsAlive() || !minion->IsCreature() || minion->IsTotem() ||
            minion->GetCreatureType() == CREATURE_TYPE_NON_COMBAT_PET)
            continue;

        clearance = std::max(clearance, boss->GetAggroRange(minion) + boss->m_CombatDistance +
                                            minion->GetCombatReach() + PET_FOLLOW_DIST + PET_MARGIN);
    }

    return clearance;
}

float RaidWaitingArmyClearance(Creature* boss, Player* bot) { return RaidWaitingClearance(boss, bot) + ARMY_SPREAD; }

bool RaidWaitsWithArmy(Player* player)
{
    return player->getClass() == CLASS_DEATH_KNIGHT && !PlayerbotAI::IsTank(player);
}

std::optional<Position> RaidWaitingRowPlace(Player* bot, Creature* boss, float bearing, float firstRow,
                                            RaidWaitingRank const& rank)
{
    std::optional<uint8> const own = rank(bot);
    Group* group = bot->GetGroup();
    if (!own || !group)
        return std::nullopt;

    std::size_t seat = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsInMap(bot))
            continue;

        std::optional<uint8> const theirs = rank(member);
        if (theirs && std::pair(*theirs, member->GetGUID()) < std::pair(*own, bot->GetGUID()))
            ++seat;
    }

    KeepOut const keepOut{At(*boss), RaidWaitingPathClearance(boss, bot)};
    Point const place = DefaultPlace(keepOut, bearing, firstRow, Seat::Caster, seat);
    return Position(place.x, place.y, boss->GetPositionZ());
}

bool RaidPrePullGather(Player* leader) { return OpenNear(leader, false); }

void OpenRaidWaitingForCount(Player* leader)
{
    WaitingState const* state = leader ? OpenState(leader) : nullptr;
    if (!state)
        OpenNear(leader, true);
}

bool CloseRaidWaiting(Player* leader)
{
    WaitingState* state = OpenState(leader);
    if (!state || state->row.ownPlaceReady)
        return false;

    state->open = false;
    return true;
}

void OnRaidReadyCheck(Player* bot, Player* caller)
{
    uint32 const instanceId = bot->GetInstanceId();
    if (!caller || caller->GetMapId() != bot->GetMapId() || caller->GetInstanceId() != instanceId ||
        !IsRaidPrePullOn(instanceId) || RaidPrePullConfigFor(bot->GetMapId()) != &RAID_WAITING_PRE_PULL)
        return;

    WaitingState& state = states.For(instanceId);
    uint32 const now = getMSTime();
    uint32& heard = state.heard[bot->GetGUID()];
    // a bot that eats or drinks reads the packet up to 20 s late, that is still the old check
    uint32 const sameForMs = heard == state.check ? SAME_CHECK_MS : LATE_HEARD_MS;
    if (!state.check || state.asker != caller->GetGUID() || getMSTimeDiff(state.askedMs, now) > sameForMs)
    {
        ++state.check;
        state.asker = caller->GetGUID();
        state.askedMs = now;
        OpenNear(caller, false);
    }

    heard = state.check;
}

bool AnswerRaidReadyCheck(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    WaitingState* state = OpenState(bot);
    if (!state || state->row.ownPlaceReady || IsSelfBot(bot) ||
        !botAI->HasStrategy("raid prepull", BOT_STATE_NON_COMBAT))
        return false;

    if (bot->IsAlive() && !bot->IsInCombat())
        state->bots[bot->GetGUID()].owesReply = true;
    else
        SendReadyCheckReply(bot, false);

    return true;
}

void TickRaidWaiting(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    WaitingState* state = bot->IsInCombat() || !bot->IsAlive() ? nullptr : OpenState(bot);
    if (!state || state->row.ownPlaceReady || IsSelfBot(bot))
        return;

    WaitingBot& record = state->bots[bot->GetGUID()];
    Creature* boss = ObjectAccessor::GetCreature(*bot, state->boss);
    if (!boss || botAI->forceRebuff.IsPending() || RunsAtZero(*state, bot))
        return;

    bool const stepsUp = state->row.stepsUp && GetRaidPrePullClock(bot);
    if (record.steppedUp != stepsUp)
    {
        record.steppedUp = stepsUp;
        record.fallsBack = !stepsUp;
        record.state = PlaceState::Unset;
        record.lookedMs = 0;
        record.failedLooks = 0;
    }

    if (!record.lookedMs || getMSTimeDiff(record.lookedMs, state->memoMs) >= LOOK_AGAIN_MS << record.failedLooks)
    {
        record.lookedMs = state->memoMs;
        std::optional<Position> const wanted =
            state->row.opening && stepsUp == state->row.stepsUp ? state->row.opening(botAI, boss) : std::nullopt;
        bool const moved = wanted.has_value() != record.wanted.has_value() ||
                           (wanted && wanted->GetExactDist2d(*record.wanted) > SPOT_MOVED);
        if (!Placed(record) || moved)
            Look(botAI, *state, record, boss, wanted);

        record.failedLooks =
            Placed(record) ? 0 : std::min<uint8>(static_cast<uint8>(record.failedLooks + 1), LOOK_DOUBLINGS);
    }

    if (Placed(record))
    {
        float const distance = bot->GetExactDist2d(record.place);
        bool const parked = distance <= (record.state == PlaceState::Parked ? UNPARK : PARK);
        record.state = parked ? PlaceState::Parked : PlaceState::Walking;
        if (parked)
        {
            record.legSet = false;
            record.fallsBack = false;
        }
        else if (!record.legSet || bot->GetExactDist2d(record.leg) <= PARK)
        {
            if (!SetLeg(bot, *state, record, KeepOutOf(state->row, bot, boss)))
                record.state = PlaceState::Blocked;
        }
    }

    if (record.state != PlaceState::Blocked)
        record.blockedMs = 0;
    else if (!record.blockedMs)
        record.blockedMs = state->memoMs;

    Reply(bot, *state, record);
}

std::optional<Position> GetRaidWaitingWalk(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    WaitingState const* state = OpenState(bot);
    WaitingBot const* record = HeldRecord(botAI);
    if (!state || !record || record->state != PlaceState::Walking || !record->legSet ||
        botAI->forceRebuff.IsPending() || RunsAtZero(*state, bot))
        return std::nullopt;

    return record->leg;
}

bool IsRaidWaitingHeld(PlayerbotAI* botAI) { return HeldRecord(botAI) != nullptr; }

bool IsRaidWaitingWalking(PlayerbotAI* botAI)
{
    WaitingBot const* record = HeldRecord(botAI);
    return record && (record->steppedUp || record->state == PlaceState::Walking);
}
