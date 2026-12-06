/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonKiting.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "AlgalonBigBang.h"
#include "AlgalonTanks.h"
#include "Creature.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
bool ConstellationLow(Unit const* unit)
{
    return unit->GetPositionZ() - ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ() <= ULDUAR_ALGALON_CONSTELLATION_LOW_Z;
}

bool IsRaidShelterHole(AlgalonEncounterState const& state, ObjectGuid const& guid, uint32 now)
{
    uint8 const reserved = ReservedHoles(state, now);
    AlgalonScanUnit const* hole = reserved ? FindScanned(state.holes, guid) : nullptr;
    if (!hole)
        return false;

    float const distance = hole->position.GetExactDist2d(ULDUAR_ALGALON_HOLD_SPOT);
    uint8 nearer = 0;
    for (AlgalonScanUnit const& other : state.holes)
    {
        float const otherDistance = other.position.GetExactDist2d(ULDUAR_ALGALON_HOLD_SPOT);
        if (other.guid != guid && (otherDistance < distance || (otherDistance == distance && other.guid < guid)))
            ++nearer;
    }

    return nearer < reserved;
}

std::vector<Position> RaidShelterPoints(AlgalonEncounterState const& state, uint32 now)
{
    std::vector<Position> points;
    for (AlgalonScanUnit const& hole : state.holes)
        if (IsRaidShelterHole(state, hole.guid, now))
            points.push_back(hole.position);

    if (state.urgent && state.holes.empty())
        if (AlgalonScanUnit const* star = UrgentStar(state))
            points.push_back(star->position);

    return points;
}

bool LineNearPoints(std::vector<Position> const& points, Position const& from, float x, float y, float clearance)
{
    return std::any_of(points.begin(), points.end(), [&](Position const& point)
                       { return SegmentDistance(from, x, y, point) < clearance; });
}

bool KiteSpotNear(AlgalonEncounterState const& state, AlgalonScanUnit const& hole, float angle, float offset,
                  Position& spot)
{
    for (float const swing : {0.0f, ULDUAR_ALGALON_KITE_SWING, -ULDUAR_ALGALON_KITE_SWING})
    {
        float const bearing = angle + swing;
        float x = hole.position.GetPositionX() + std::cos(bearing) * offset;
        float y = hole.position.GetPositionY() + std::sin(bearing) * offset;
        ClampIntoRoom(x, y);

        float const dx = x - hole.position.GetPositionX();
        float const dy = y - hole.position.GetPositionY();
        if (std::hypot(dx, dy) < ULDUAR_ALGALON_KITE_MIN_OFFSET || dx * std::cos(angle) + dy * std::sin(angle) <= 0.0f)
            continue;

        bool const clear =
            std::none_of(state.holes.begin(), state.holes.end(), [&](AlgalonScanUnit const& other)
                         { return other.guid != hole.guid &&
                                  other.position.GetExactDist2d(x, y) < ULDUAR_ALGALON_HOLE_EXIT_RADIUS; });
        if (!clear)
            continue;

        spot = Position(x, y, hole.position.GetPositionZ());
        return true;
    }

    return false;
}

bool KiteableHole(AlgalonEncounterState const& state, AlgalonScanUnit const& hole, uint32 now)
{
    return !state.kiteRefusedHoles.count(hole.guid) && !IsRaidShelterHole(state, hole.guid, now) &&
           !OnlyHoleWithin(state, hole, ULDUAR_ALGALON_HOLD_SPOT, ULDUAR_ALGALON_TANK_SHELTER_REACH) &&
           !OnlyHoleWithin(state, hole, ULDUAR_ALGALON_TANK_SLOT, ULDUAR_ALGALON_TANK_SHELTER_REACH);
}

bool KiteHoleFits(AlgalonEncounterState const& state, AlgalonScanUnit const& hole, Position const& from, bool loose,
                  std::vector<Position> const& points)
{
    Position cross;
    float const toward = hole.position.GetAngle(&from);
    float const away = Position::NormalizeOrientation(toward + static_cast<float>(M_PI));
    if (!KiteSpotNear(state, hole, away, ULDUAR_ALGALON_BLACK_HOLE_KITE_OFFSET, cross))
        return false;

    float const clearance = ULDUAR_ALGALON_HOLE_PATH_CLEARANCE;
    if (loose)
        return !LineNearPoints(points, from, cross.GetPositionX(), cross.GetPositionY(), clearance);

    Position stage;
    return KiteSpotNear(state, hole, toward, ULDUAR_ALGALON_KITE_STAGE_OFFSET, stage) &&
           !LineNearPoints(points, from, stage.GetPositionX(), stage.GetPositionY(), clearance) &&
           !LineNearPoints(points, stage, cross.GetPositionX(), cross.GetPositionY(), clearance);
}

bool HeldKitePossible(AlgalonEncounterState const& state, Player* bot, uint32 now)
{
    float qx = 0.0f;
    float qy = 0.0f;
    uint32 count = 0;
    for (AlgalonScanUnit const& scanned : state.constellations)
    {
        Creature* unit = scanned.active ? Resolve(bot, scanned.guid) : nullptr;
        if (!unit || unit->GetVictim() != bot || !ConstellationLow(unit))
            continue;

        qx += unit->GetPositionX();
        qy += unit->GetPositionY();
        ++count;
    }

    if (!count)
        return false;

    auto const latched = state.kiteHoleAssignments.find(bot->GetGUID());
    if (latched != state.kiteHoleAssignments.end())
        if (AlgalonScanUnit const* hole = FindScanned(state.holes, latched->second))
            if (KiteableHole(state, *hole, now))
                return true;

    Position const from(qx / count, qy / count, bot->GetPositionZ());
    std::vector<Position> const points = RaidShelterPoints(state, now);
    return std::any_of(state.holes.begin(), state.holes.end(), [&](AlgalonScanUnit const& hole)
                       { return KiteableHole(state, hole, now) && KiteHoleFits(state, hole, from, false, points); });
}

bool BehindAllowed(AlgalonEncounterState const& state, uint32 now)
{
    return !state.bigBangCasting && !BigBangDueWithin(state, ULDUAR_ALGALON_GATHER_LEAD_SECONDS, now) &&
           state.holes.size() > ReservedHoles(state, now);
}

std::vector<Position> HeldPositions(AlgalonEncounterState const& state, Player* bot)
{
    std::vector<Position> held;
    for (AlgalonScanUnit const& scanned : state.constellations)
    {
        Creature* unit = scanned.active ? Resolve(bot, scanned.guid) : nullptr;
        if (unit && unit->GetVictim() == bot && ConstellationLow(unit))
            held.push_back(unit->GetPosition());
    }

    return held;
}

bool HeldLineNear(Position const& from, std::vector<Position> const& points, float x, float y, float clearance)
{
    return std::any_of(points.begin(), points.end(),
                       [&](Position const& point)
                       {
                           float const toward =
                               (point.GetPositionX() - from.GetPositionX()) * (x - from.GetPositionX()) +
                               (point.GetPositionY() - from.GetPositionY()) * (y - from.GetPositionY());
                           return toward > 0.0f && SegmentDistance(from, x, y, point) < clearance;
                       });
}

bool HeldLinesClear(std::vector<Position> const& held, std::vector<Position> const& points, float x, float y,
                    float clearance)
{
    return std::none_of(held.begin(), held.end(), [&](Position const& from)
                        { return HeldLineNear(from, points, x, y, clearance); });
}

bool HandlerSpotClear(AlgalonEncounterState const& state, std::vector<Position> const& points, Unit const* boss,
                      float x, float y, float keep)
{
    if (!AlgalonSpotInRoom(x, y) || !ClearOfHoles(state, x, y) || !ClearOfMarkers(state, x, y) ||
        (boss && boss->GetExactDist2d(x, y) < ULDUAR_ALGALON_FORMATION_CLEARANCE))
        return false;

    return std::none_of(points.begin(), points.end(),
                        [x, y, keep](Position const& point) { return point.GetExactDist2d(x, y) < keep; });
}

bool KeepSpot(AlgalonEncounterState const& state, Player* bot, uint32 now, Position& spot, bool* lined = nullptr)
{
    std::vector<Position> const points = RaidShelterPoints(state, now);
    Position const from = bot->GetPosition();
    std::vector<Position> crowding;
    for (Position const& point : points)
        if (point.GetExactDist2d(from) < ULDUAR_ALGALON_HANDLER_HOLE_CLEARANCE)
            crowding.push_back(point);

    std::vector<Position> const held = points.empty() ? std::vector<Position>() : HeldPositions(state, bot);
    bool const crossed =
        !HeldLinesClear(held, points, from.GetPositionX(), from.GetPositionY(), ULDUAR_ALGALON_HOLE_PATH_CLEARANCE);
    if (crowding.empty() && !crossed)
        return false;

    if (lined)
        *lined = crossed;

    Unit* boss = Resolve(bot, state.boss);
    float const keep = ULDUAR_ALGALON_HANDLER_HOLE_CLEARANCE + ULDUAR_ALGALON_HANDLER_KEEP_MARGIN;
    float const lineKeep = ULDUAR_ALGALON_HOLE_PATH_CLEARANCE + ULDUAR_ALGALON_HANDLER_KEEP_MARGIN;
    for (float radius = ULDUAR_ALGALON_SWEEP_STEP; radius <= keep * 2.0f; radius += ULDUAR_ALGALON_SWEEP_STEP)
    {
        float widest = -1.0f;
        for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
        {
            float const angle = static_cast<float>(step) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP;
            float const x = from.GetPositionX() + std::cos(angle) * radius;
            float const y = from.GetPositionY() + std::sin(angle) * radius;
            float gap = std::numeric_limits<float>::max();
            bool away = true;
            for (Position const& point : crowding)
            {
                gap = std::min(gap, point.GetExactDist2d(x, y));
                away = away && (x - from.GetPositionX()) * (from.GetPositionX() - point.GetPositionX()) +
                                       (y - from.GetPositionY()) * (from.GetPositionY() - point.GetPositionY()) >=
                                   0.0f;
            }

            if (!away || gap <= widest || !HandlerSpotClear(state, points, boss, x, y, keep) ||
                !HeldLinesClear(held, points, x, y, lineKeep))
                continue;

            widest = gap;
            spot = Position(x, y, ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ());
        }

        if (widest >= 0.0f)
            return true;
    }

    return false;
}

bool OffTankTauntSafe(AlgalonEncounterState const& state, PlayerbotAI* botAI, Player* bot, uint32 now)
{
    if ((!BigBangDueWithin(state, ULDUAR_ALGALON_OFFTANK_TAUNT_SECONDS, now) && state.healerFirst.IsEmpty()) ||
        !ClassTauntReady(botAI) || AlgalonStaysOut(bot) || AlgalonTakesBossNow(bot))
        return false;

    Player* holder = GetAlgalonBossTank(botAI);
    if (!holder || holder == bot || !state.swapPair.count(holder->GetGUID()) || IsAlgalonPhased(holder) ||
        holder->GetHealthPct() < ULDUAR_ALGALON_HOLDER_URGENT_PCT ||
        GetAlgalonPhasePunchStacks(holder) + 1 >= ULDUAR_ALGALON_PHASE_PUNCH_SWAP_STACKS)
        return false;

    return !state.disperser.IsEmpty() ||
           !BigBangDueWithin(state, ULDUAR_ALGALON_EARLY_SWAP_SECONDS, now + ULDUAR_ALGALON_TAUNT_COOLDOWN_MS);
}

bool ConstellationPathClear(AlgalonEncounterState const& state, Unit const* constellation, Player* bot)
{
    Position const from = constellation->GetPosition();
    return std::none_of(state.holes.begin(), state.holes.end(),
                        [&](AlgalonScanUnit const& hole)
                        {
                            return SegmentDistance(from, bot->GetPositionX(), bot->GetPositionY(), hole.position) <
                                   ULDUAR_ALGALON_HOLE_PATH_CLEARANCE;
                        });
}
}

AlgalonTauntLine TauntLine(AlgalonEncounterState const& state, Player* bot, Unit const* constellation, uint32 now,
                           Position& spot)
{
    std::vector<Position> const points = RaidShelterPoints(state, now);
    Position const from = constellation->GetPosition();
    if (!LineNearPoints(points, from, bot->GetPositionX(), bot->GetPositionY(), ULDUAR_ALGALON_HOLE_PATH_CLEARANCE))
        return AlgalonTauntLine::Clear;

    float closest = std::numeric_limits<float>::max();
    for (Position const& point : points)
        closest = std::min(closest, point.GetExactDist2d(from));

    float const lineKeep = std::clamp(closest - ULDUAR_ALGALON_TAUNT_LINE_SLACK,
                                      ULDUAR_ALGALON_HOLE_PATH_CLEARANCE + ULDUAR_ALGALON_TAUNT_LINE_SLACK,
                                      ULDUAR_ALGALON_HOLE_DETOUR_RADIUS);
    Unit* boss = Resolve(bot, state.boss);
    std::vector<Position> const held = HeldPositions(state, bot);
    float best = std::numeric_limits<float>::max();
    for (float const reach : {ULDUAR_ALGALON_TAUNT_SPOT_NEAR, ULDUAR_ALGALON_TAUNT_SPOT_FAR})
    {
        for (uint8 step = 0; step < ULDUAR_ALGALON_SWEEP_BEARINGS; ++step)
        {
            float const angle = static_cast<float>(step) * ULDUAR_ALGALON_SWEEP_ANGLE_STEP;
            float const x = from.GetPositionX() + std::cos(angle) * reach;
            float const y = from.GetPositionY() + std::sin(angle) * reach;
            float const distance = bot->GetExactDist2d(x, y);
            if (distance >= best ||
                !HandlerSpotClear(state, points, boss, x, y, ULDUAR_ALGALON_HANDLER_HOLE_CLEARANCE) ||
                LineNearPoints(points, from, x, y, lineKeep) ||
                !HeldLinesClear(held, points, x, y, ULDUAR_ALGALON_HOLE_PATH_CLEARANCE))
                continue;

            best = distance;
            spot = Position(x, y, ULDUAR_ALGALON_ROOM_CENTER.GetPositionZ());
        }
    }

    return best == std::numeric_limits<float>::max() ? AlgalonTauntLine::Blocked : AlgalonTauntLine::Side;
}

Player* ElectHandler(Player* bot, AlgalonEncounterState const& state, std::vector<Player*> const& tanks)
{
    for (Player* tank : tanks)
        if (InFight(tank) && IsBot(tank) && !state.swapPair.count(tank->GetGUID()))
            return tank;

    Group* group = bot->GetGroup();
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!group || !botAI)
        return nullptr;

    Player* holder = GetAlgalonBossTank(botAI);
    Player* keeper = holder && state.swapPair.count(holder->GetGUID()) ? holder : GetAlgalonPickupTank(botAI);
    for (ObjectGuid const& guid : state.swapPair)
    {
        Player* tank = FindGroupMember(group, guid);
        if (tank != keeper && InFight(tank) && IsBot(tank))
            return tank;
    }

    return nullptr;
}

Player* GetAlgalonHandler(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    return state ? FindGroupMember(bot->GetGroup(), state->handler) : nullptr;
}

bool IsAlgalonHandler(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && bot->GetGroup() && state->handler == bot->GetGUID();
}

namespace
{
Unit* HandlerConstellation(AlgalonEncounterState const* state, Player* bot, uint32 now, bool& dropKite)
{
    bool const gathering =
        state->bigBangCasting || BigBangDueWithin(*state, ULDUAR_ALGALON_GATHER_LEAD_SECONDS, now);
    Creature* loose = nullptr;
    Creature* held = nullptr;
    Creature* heldLow = nullptr;
    float looseDistance = std::numeric_limits<float>::max();
    for (AlgalonScanUnit const& constellation : state->constellations)
    {
        Creature* unit = constellation.active ? Resolve(bot, constellation.guid) : nullptr;
        if (!unit)
            continue;

        if (unit->GetVictim() == bot)
        {
            held = held ? held : unit;
            heldLow = heldLow || !ConstellationLow(unit) ? heldLow : unit;
            continue;
        }

        if (!gathering && !ConstellationLow(unit))
            continue;

        float const distance = bot->GetExactDist2d(unit->GetPositionX(), unit->GetPositionY());
        if (distance < looseDistance)
        {
            loose = unit;
            looseDistance = distance;
        }
    }

    bool const spare = state->holes.size() > ReservedHoles(*state, now);
    bool const kiting = !gathering && heldLow && spare;
    bool const kiteFirst = loose && kiting && HeldKitePossible(*state, bot, now);
    Unit* chosen = nullptr;
    bool keeping = false;
    Position spot;
    bool lined = false;
    bool const keepable = held && KeepSpot(*state, bot, now, spot, &lined);
    if (keepable && lined)
    {
        chosen = held;
        keeping = true;
    }
    else if (loose && !kiteFirst)
        chosen = loose;
    else if (keepable && !kiting)
    {
        chosen = held;
        keeping = true;
    }
    else if (!(held && gathering) && heldLow && spare)
        chosen = heldLow;

    auto const kite = state->kiteHoleAssignments.find(bot->GetGUID());
    bool const keepKite = held && gathering &&
                          !(kite != state->kiteHoleAssignments.end() && IsRaidShelterHole(*state, kite->second, now));
    dropKite = (!chosen || keeping) && !keepKite;
    return chosen;
}
}

Unit* GetAlgalonHandlerConstellation(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !state->engaged || state->handler != bot->GetGUID())
        return nullptr;

    bool dropKite = false;
    return HandlerConstellation(state, bot, getMSTime(), dropKite);
}

void ReleaseKiteHoles(AlgalonEncounterState& state, Player* handler, uint32 now)
{
    std::vector<ObjectGuid> stale;
    for (auto const& kite : state.kiteHoleAssignments)
        if (!handler || kite.first != handler->GetGUID())
            stale.push_back(kite.first);

    bool dropKite = false;
    if (handler)
        HandlerConstellation(&state, handler, now, dropKite);

    if (dropKite)
        stale.push_back(handler->GetGUID());

    for (ObjectGuid const& guid : stale)
        state.kiteHoleAssignments.erase(guid);
}

Unit* GetAlgalonOffTankConstellation(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    if (!state || !botAI || !state->engaged || state->constellations.empty() ||
        !state->swapPair.count(bot->GetGUID()) || state->handler == bot->GetGUID() || IsAlgalonPhased(bot) ||
        !OffTankTauntSafe(*state, botAI, bot, getMSTime()))
        return nullptr;

    Player* handler = FindGroupMember(bot->GetGroup(), state->handler);
    ObjectGuid const handlerPick = handler ? handler->GetTarget() : ObjectGuid::Empty;
    Creature* chosen = nullptr;
    float nearest = ULDUAR_ALGALON_TAUNT_REACH;
    for (AlgalonScanUnit const& constellation : state->constellations)
    {
        Creature* unit =
            constellation.active && constellation.guid != handlerPick ? Resolve(bot, constellation.guid) : nullptr;
        Player* victim = unit && unit->GetVictim() ? unit->GetVictim()->ToPlayer() : nullptr;
        if (!victim || !PlayerbotAI::IsHeal(victim))
            continue;

        float const distance = bot->GetExactDist(unit);
        if (distance <= nearest && ConstellationPathClear(*state, unit, bot))
        {
            chosen = unit;
            nearest = distance;
        }
    }

    return chosen;
}

bool GetAlgalonKiteSpot(Player* bot, Unit* constellation, Position& spot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !constellation)
        return false;

    uint32 const now = getMSTime();
    ObjectGuid const guid = bot->GetGUID();

    std::vector<Creature*> held;
    bool allCasting = true;
    bool anyCasting = false;
    float qx = 0.0f;
    float qy = 0.0f;
    for (AlgalonScanUnit const& scanned : state->constellations)
    {
        Creature* unit = scanned.active ? Resolve(bot, scanned.guid) : nullptr;
        if (!unit || unit->GetVictim() != bot || !ConstellationLow(unit))
            continue;

        held.push_back(unit);
        qx += unit->GetPositionX();
        qy += unit->GetPositionY();
        bool const casting = unit->HasUnitState(UNIT_STATE_CASTING);
        allCasting = allCasting && casting;
        anyCasting = anyCasting || casting;
    }

    bool const loose = constellation->GetVictim() != bot;
    Position const from = loose || held.empty()
                              ? constellation->GetPosition()
                              : Position(qx / held.size(), qy / held.size(), constellation->GetPositionZ());

    AlgalonScanUnit const* hole = nullptr;
    auto const latched = state->kiteHoleAssignments.find(guid);
    if (latched != state->kiteHoleAssignments.end())
        hole = FindScanned(state->holes, latched->second);

    auto const previous = state->kites.find(guid);
    bool const otherTarget =
        loose && (previous == state->kites.end() || previous->second.looseTarget != constellation->GetGUID());
    if (hole && (!KiteableHole(*state, *hole, now) || otherTarget))
    {
        hole = nullptr;
        DropAlgalonKite(bot);
    }

    if (!hole)
    {
        std::vector<AlgalonScanUnit const*> candidates;
        for (AlgalonScanUnit const& candidate : state->holes)
            if (KiteableHole(*state, candidate, now))
                candidates.push_back(&candidate);

        std::sort(candidates.begin(), candidates.end(), [&from](AlgalonScanUnit const* a, AlgalonScanUnit const* b)
                  { return from.GetExactDist2d(a->position) < from.GetExactDist2d(b->position); });

        std::vector<Position> const points = RaidShelterPoints(*state, now);
        for (AlgalonScanUnit const* candidate : candidates)
        {
            if (KiteHoleFits(*state, *candidate, from, loose, points))
            {
                hole = candidate;
                break;
            }
        }

        if (!hole)
        {
            DropAlgalonKite(bot);
            return false;
        }

        AlgalonKite fresh;
        fresh.sinceMs = now;
        if (loose)
            fresh.looseTarget = constellation->GetGUID();
        StartAlgalonKite(bot, hole->guid, fresh);
    }

    auto const current = state->kites.find(guid);
    AlgalonKite kite = current != state->kites.end() ? current->second : AlgalonKite();
    float const toward = hole->position.GetAngle(&from);
    float const away = Position::NormalizeOrientation(toward + static_cast<float>(M_PI));

    auto const enter = [&kite, now](AlgalonKiteStage next)
    {
        kite.stage = next;
        kite.sinceMs = now;
        kite.hasSpot = false;
    };

    if (loose)
    {
        if (!kite.hasSpot || constellation->GetExactDist2d(kite.spot) > ULDUAR_ALGALON_TAUNT_REACH)
            kite.hasSpot = KiteSpotNear(*state, *hole, away, ULDUAR_ALGALON_BLACK_HOLE_KITE_OFFSET, kite.spot);
    }
    else
    {
        if (!kite.looseTarget.IsEmpty())
        {
            kite.looseTarget = ObjectGuid::Empty;
            kite.hasSpot = false;
        }

        if (kite.stage == AlgalonKiteStage::Stage)
        {
            float const dx = bot->GetPositionX() - hole->position.GetPositionX();
            float const dy = bot->GetPositionY() - hole->position.GetPositionY();
            float const out = std::hypot(dx, dy);
            if (out >= ULDUAR_ALGALON_KITE_MIN_OFFSET && out <= ULDUAR_ALGALON_KITE_STAGE_OFFSET &&
                dx * std::cos(away) + dy * std::sin(away) >= out * 0.5f)
                enter(AlgalonKiteStage::Cross);
        }

        if (kite.stage == AlgalonKiteStage::Parked &&
            getMSTimeDiff(kite.sinceMs, now) >= ULDUAR_ALGALON_KITE_RETRY_MS &&
            std::any_of(held.begin(), held.end(), [bot, hole](Creature* unit)
                        { return bot->GetExactDist2d(unit) <= ULDUAR_ALGALON_KITE_BESIDE &&
                                 hole->position.GetExactDist2d(unit) > ULDUAR_ALGALON_CONSTELLATION_EAT_RADIUS; }))
            enter(AlgalonKiteStage::Stage);

        if ((kite.stage == AlgalonKiteStage::Stage || kite.stage == AlgalonKiteStage::Cross) &&
            getMSTimeDiff(kite.sinceMs, now) >= ULDUAR_ALGALON_KITE_STALL_MS)
        {
            DropAlgalonKite(bot);
            return false;
        }

        if (kite.stage == AlgalonKiteStage::Wait &&
            (allCasting || (anyCasting && getMSTimeDiff(kite.sinceMs, now) >= ULDUAR_ALGALON_KITE_WAIT_MS)))
            enter(AlgalonKiteStage::Cross);

        if (!kite.hasSpot)
        {
            bool const staging = kite.stage == AlgalonKiteStage::Stage || kite.stage == AlgalonKiteStage::Wait;
            kite.hasSpot = KiteSpotNear(*state, *hole, staging ? toward : away,
                                        staging ? ULDUAR_ALGALON_KITE_STAGE_OFFSET : ULDUAR_ALGALON_BLACK_HOLE_KITE_OFFSET,
                                        kite.spot);
        }

        if (kite.hasSpot && bot->GetExactDist2d(kite.spot) <= ULDUAR_ALGALON_SLOT_TOLERANCE &&
            (kite.stage == AlgalonKiteStage::Stage || kite.stage == AlgalonKiteStage::Cross))
        {
            Position const reached = kite.spot;
            enter(kite.stage == AlgalonKiteStage::Stage ? AlgalonKiteStage::Wait : AlgalonKiteStage::Parked);
            kite.spot = reached;
            kite.hasSpot = true;
        }
    }

    if (!kite.hasSpot)
    {
        DropAlgalonKite(bot);
        return false;
    }

    spot = ValidateFloorPoint(bot, kite.spot);
    if (!loose && (kite.stage == AlgalonKiteStage::Stage || kite.stage == AlgalonKiteStage::Cross) &&
        spot.GetExactDist2d(kite.spot) > ULDUAR_ALGALON_SLOT_TOLERANCE)
    {
        RefuseAlgalonKiteHole(bot, hole->guid);

        return false;
    }

    NoteAlgalonKite(bot, kite);
    return true;
}

bool AlgalonKiteBehind(Player* bot, Unit* constellation, Position& spot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !constellation || constellation->GetVictim() == bot || !BehindAllowed(*state, getMSTime()))
        return false;

    if (!GetAlgalonKiteSpot(bot, constellation, spot))
        return false;

    if (constellation->GetExactDist2d(spot) > ULDUAR_ALGALON_TAUNT_REACH)
    {
        DropAlgalonKite(bot);
        return false;
    }

    return true;
}

bool AlgalonKitingBehind(Player* bot, Unit* constellation)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !constellation || constellation->GetVictim() == bot || !BehindAllowed(*state, getMSTime()))
        return false;

    auto const kite = state->kites.find(bot->GetGUID());
    return kite != state->kites.end() && kite->second.hasSpot &&
           kite->second.looseTarget == constellation->GetGUID();
}

bool GetAlgalonKeepSpot(Player* bot, Position& spot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || state->handler != bot->GetGUID())
        return false;

    uint32 const now = getMSTime();
    bool const gathering =
        state->bigBangCasting || BigBangDueWithin(*state, ULDUAR_ALGALON_GATHER_LEAD_SECONDS, now);
    bool const spare = state->holes.size() > ReservedHoles(*state, now);
    bool held = false;
    bool heldLow = false;
    for (AlgalonScanUnit const& constellation : state->constellations)
    {
        Creature* unit = constellation.active ? Resolve(bot, constellation.guid) : nullptr;
        if (!unit || unit->GetVictim() != bot)
            continue;

        held = true;
        heldLow = heldLow || ConstellationLow(unit);
    }

    bool lined = false;
    if (!held || !KeepSpot(*state, bot, now, spot, &lined) || (!lined && !gathering && heldLow && spare))
        return false;

    return true;
}

AlgalonTauntLine GetAlgalonTauntLine(Player* bot, Unit* constellation, Position& spot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !constellation || constellation->GetVictim() == bot)
        return AlgalonTauntLine::Clear;

    return TauntLine(*state, bot, constellation, getMSTime(), spot);
}

Unit* GetAlgalonLooseDarkMatter(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || !state->engaged || state->handler != bot->GetGUID())
        return nullptr;

    Unit* loosest = nullptr;
    float lowestVictimHealth = std::numeric_limits<float>::max();
    for (AlgalonScanUnit const& scanned : state->darkMatter)
    {
        Creature* darkMatter = Resolve(bot, scanned.guid);
        Unit* victim = darkMatter ? darkMatter->GetVictim() : nullptr;
        if (!darkMatter || victim == bot)
            continue;

        float const victimHealth = victim ? victim->GetHealthPct() : 100.0f;
        if (victimHealth < lowestVictimHealth)
        {
            loosest = darkMatter;
            lowestVictimHealth = victimHealth;
        }
    }

    return loosest;
}

bool IsAlgalonConstellationTauntDue(PlayerbotAI* botAI, Player* bot)
{
    if (IsAlgalonPhased(bot) || !AlgalonEngaged(botAI) || AlgalonBigBangCasting(botAI) || AlgalonTakesBossNow(bot))
        return false;

    Unit* constellation = GetAlgalonHandlerConstellation(bot);
    return constellation && constellation->GetVictim() != bot;
}

bool IsAlgalonOffTankTauntDue(PlayerbotAI* botAI, Player* bot)
{
    return AlgalonEngaged(botAI) && !AlgalonBigBangCasting(botAI) && GetAlgalonOffTankConstellation(bot) != nullptr;
}

bool IsAlgalonDarkMatterTankDue(PlayerbotAI* botAI, Player* bot)
{
    if (IsAlgalonPhased(bot) || !AlgalonEngaged(botAI) || AlgalonBigBangCasting(botAI))
        return false;

    return GetAlgalonLooseDarkMatter(bot) != nullptr;
}

bool IsAlgalonConstellationKiteDue(PlayerbotAI* botAI, Player* bot)
{
    if (IsAlgalonPhased(bot) || !AlgalonEngaged(botAI) || AlgalonBigBangCasting(botAI) || AlgalonTakesBossNow(bot))
        return false;

    Unit* constellation = GetAlgalonHandlerConstellation(bot);
    return constellation && constellation->GetVictim() == bot;
}
}
