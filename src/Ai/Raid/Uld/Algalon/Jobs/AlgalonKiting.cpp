/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonKiting.h"
#include "AlgalonBigBang.h"
#include "AlgalonDodge.h"
#include "AlgalonTanks.h"
#include "Creature.h"
#include "Playerbots.h"
#include "Timer.h"
#include <algorithm>
#include <limits>

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
struct KeepPlan
{
    Position spot;
    bool lined = false;
};

struct HandlerPick
{
    Creature* unit = nullptr;
    bool dropKite = false;
};

bool ConstellationLow(Unit const* unit)
{
    return unit->GetPositionZ() - ULDUAR_ALGALON_FLOOR_Z <= ULDUAR_ALGALON_CONSTELLATION_LOW_Z;
}

std::vector<Creature*> ActiveConstellations(AlgalonEncounterState const& state, Player* bot)
{
    std::vector<Creature*> units;
    for (AlgalonScanUnit const& scanned : state.constellations)
        if (Creature* unit = scanned.active ? Resolve(bot, scanned.guid) : nullptr)
            units.push_back(unit);

    return units;
}

std::vector<Creature*> HeldLow(AlgalonEncounterState const& state, Player* bot)
{
    std::vector<Creature*> held = ActiveConstellations(state, bot);
    held.erase(std::remove_if(held.begin(), held.end(), [bot](Creature* unit)
                              { return unit->GetVictim() != bot || !ConstellationLow(unit); }), held.end());
    return held;
}

Position Centre(std::vector<Creature*> const& units, float z)
{
    float x = 0.0f;
    float y = 0.0f;
    for (Creature* unit : units)
    {
        x += unit->GetPositionX();
        y += unit->GetPositionY();
    }

    return Position(x / units.size(), y / units.size(), z);
}

bool Gathering(AlgalonEncounterState const& state, uint32 now)
{
    return state.bigBangCasting || BigBangDueWithin(state, ULDUAR_ALGALON_GATHER_LEAD_SECONDS, now);
}

bool HoleToSpare(AlgalonEncounterState const& state, uint32 now)
{
    return state.holes.size() > ReservedHoles(state, now);
}

bool IsRaidShelterHole(AlgalonEncounterState const& state, ObjectGuid const& guid, uint32 now)
{
    uint8 const reserved = ReservedHoles(state, now);
    AlgalonScanUnit const* hole = reserved ? FindScanned(state.holes, guid) : nullptr;
    auto const rank = [](AlgalonScanUnit const& unit)
    { return std::make_pair(unit.position.GetExactDist2d(ULDUAR_ALGALON_HOLD_SPOT), unit.guid); };
    return hole && std::count_if(state.holes.begin(), state.holes.end(), [&](AlgalonScanUnit const& other)
                                 { return rank(other) < rank(*hole); }) < reserved;
}

std::vector<Position> RaidShelterPoints(AlgalonEncounterState const& state, uint32 now)
{
    std::vector<Position> points;
    for (AlgalonScanUnit const& hole : state.holes)
        if (IsRaidShelterHole(state, hole.guid, now))
            points.push_back(hole.position);

    AlgalonScanUnit const* star = state.urgent && state.holes.empty() ? UrgentStar(state) : nullptr;
    if (star)
        points.push_back(star->position);

    return points;
}

bool LineNearPoints(std::vector<Position> const& points, Position const& from, Position const& to, float clearance)
{
    return std::any_of(points.begin(), points.end(), [&](Position const& point)
                       { return SegmentDistance(from, to, point) < clearance; });
}

float Along(Position const& from, Position const& to, Position const& point)
{
    return (point.GetPositionX() - from.GetPositionX()) * (to.GetPositionX() - from.GetPositionX()) +
           (point.GetPositionY() - from.GetPositionY()) * (to.GetPositionY() - from.GetPositionY());
}

std::optional<Position> KiteSpotNear(AlgalonEncounterState const& state, AlgalonScanUnit const& hole, float angle,
                                     float offset)
{
    for (float const swing : {0.0f, ULDUAR_ALGALON_KITE_SWING, -ULDUAR_ALGALON_KITE_SWING})
    {
        Position const spot =
            ClampIntoRoom(SpotAt(hole.position, angle + swing, offset, hole.position.GetPositionZ()));
        float const dx = spot.GetPositionX() - hole.position.GetPositionX();
        float const dy = spot.GetPositionY() - hole.position.GetPositionY();
        if (std::hypot(dx, dy) >= ULDUAR_ALGALON_KITE_MIN_OFFSET &&
            dx * std::cos(angle) + dy * std::sin(angle) > 0.0f &&
            std::none_of(state.holes.begin(), state.holes.end(), [&](AlgalonScanUnit const& other)
                         { return other.guid != hole.guid &&
                                  other.position.GetExactDist2d(spot) < ULDUAR_ALGALON_HOLE_EXIT_RADIUS; }))
            return spot;
    }

    return std::nullopt;
}

bool KiteableHole(AlgalonEncounterState const& state, AlgalonScanUnit const& hole, uint32 now)
{
    return !state.kiteRefusedHoles.count(hole.guid) && !IsRaidShelterHole(state, hole.guid, now) &&
           !OnlyHoleWithin(state, hole, ULDUAR_ALGALON_HOLD_SPOT, ULDUAR_ALGALON_TANK_SHELTER_REACH) &&
           !OnlyHoleWithin(state, hole, ULDUAR_ALGALON_TANK_SLOT, ULDUAR_ALGALON_TANK_SHELTER_REACH);
}

float AwayFrom(AlgalonScanUnit const& hole, Position const& from)
{
    return Position::NormalizeOrientation(hole.position.GetAngle(&from) + static_cast<float>(M_PI));
}

AlgalonScanUnit const* NearestKiteHole(AlgalonEncounterState const& state, Position const& from, bool loose,
                                       uint32 now)
{
    std::vector<Position> const points = RaidShelterPoints(state, now);
    auto const open = [&](Position const& start, Position const& end)
    { return !LineNearPoints(points, start, end, ULDUAR_ALGALON_HOLE_PATH_CLEARANCE); };
    auto const fits = [&](AlgalonScanUnit const& hole)
    {
        if (!KiteableHole(state, hole, now))
            return false;

        std::optional<Position> const cross =
            KiteSpotNear(state, hole, AwayFrom(hole, from), ULDUAR_ALGALON_BLACK_HOLE_KITE_OFFSET);
        if (!cross || loose)
            return cross && open(from, *cross);

        std::optional<Position> const stage =
            KiteSpotNear(state, hole, hole.position.GetAngle(&from), ULDUAR_ALGALON_KITE_STAGE_OFFSET);
        return stage && open(from, *stage) && open(*stage, *cross);
    };
    return Cheapest(
        state.holes, [&from](AlgalonScanUnit const& hole) { return from.GetExactDist2d(hole.position); }, fits);
}

AlgalonScanUnit const* LatchedKiteHole(AlgalonEncounterState const& state, Player* bot)
{
    auto const latched = state.kiteHoleAssignments.find(bot->GetGUID());
    return latched != state.kiteHoleAssignments.end() ? FindScanned(state.holes, latched->second) : nullptr;
}

bool HeldKitePossible(AlgalonEncounterState const& state, Player* bot, uint32 now)
{
    std::vector<Creature*> const held = HeldLow(state, bot);
    AlgalonScanUnit const* latched = LatchedKiteHole(state, bot);
    return !held.empty() && ((latched && KiteableHole(state, *latched, now)) ||
                             NearestKiteHole(state, Centre(held, bot->GetPositionZ()), false, now));
}

bool HeldLinesClear(std::vector<Creature*> const& held, std::vector<Position> const& points, Position const& to,
                    float clearance)
{
    return std::none_of(held.begin(), held.end(),
                        [&](Creature* unit)
                        {
                            return std::any_of(points.begin(), points.end(), [&](Position const& point)
                                               { return Along(*unit, to, point) > 0.0f &&
                                                        SegmentDistance(*unit, to, point) < clearance; });
                        });
}

bool HandlerSpotClear(AlgalonEncounterState const& state, std::vector<Position> const& points, Unit const* boss,
                      Position const& spot, float keep)
{
    return AlgalonSpotInRoom(spot) && ClearOfHoles(state, spot) && ClearOfMarkers(state, spot) &&
           (!boss || boss->GetExactDist2d(spot) >= ULDUAR_ALGALON_FORMATION_CLEARANCE) &&
           std::none_of(points.begin(), points.end(),
                        [&](Position const& point) { return point.GetExactDist2d(spot) < keep; });
}

std::optional<KeepPlan> KeepSpot(AlgalonEncounterState const& state, Player* bot, uint32 now)
{
    std::vector<Position> const points = RaidShelterPoints(state, now);
    Position const from = bot->GetPosition();
    std::vector<Position> crowding;
    for (Position const& point : points)
        if (point.GetExactDist2d(from) < ULDUAR_ALGALON_HANDLER_HOLE_CLEARANCE)
            crowding.push_back(point);

    std::vector<Creature*> const held = points.empty() ? std::vector<Creature*>() : HeldLow(state, bot);
    bool const crossed = !HeldLinesClear(held, points, from, ULDUAR_ALGALON_HOLE_PATH_CLEARANCE);
    if (crowding.empty() && !crossed)
        return std::nullopt;

    Unit* boss = Resolve(bot, state.boss);
    float const keep = ULDUAR_ALGALON_HANDLER_HOLE_CLEARANCE + ULDUAR_ALGALON_HANDLER_KEEP_MARGIN;
    float const lineKeep = ULDUAR_ALGALON_HOLE_PATH_CLEARANCE + ULDUAR_ALGALON_HANDLER_KEEP_MARGIN;
    auto const widestGap = [&crowding](Position const& spot)
    {
        float gap = std::numeric_limits<float>::max();
        for (Position const& point : crowding)
            gap = std::min(gap, point.GetExactDist2d(spot));

        return -gap;
    };
    auto const open = [&](Position const& spot)
    {
        return std::none_of(crowding.begin(), crowding.end(),
                            [&](Position const& point) { return Along(from, spot, point) > 0.0f; }) &&
               HandlerSpotClear(state, points, boss, spot, keep) && HeldLinesClear(held, points, spot, lineKeep);
    };
    for (float radius = ULDUAR_ALGALON_SWEEP_STEP; radius <= keep * 2.0f; radius += ULDUAR_ALGALON_SWEEP_STEP)
    {
        Ring const ring = RingAround(from, radius);
        if (Position const* spot = Cheapest(ring, widestGap, open))
            return KeepPlan{*spot, crossed};
    }

    return std::nullopt;
}

bool KitingBehind(AlgalonEncounterState const& state, Player* bot, Unit* constellation, uint32 now)
{
    if (constellation->GetVictim() == bot || Gathering(state, now) || !HoleToSpare(state, now))
        return false;

    auto const kite = state.kites.find(bot->GetGUID());
    return kite != state.kites.end() && kite->second.hasSpot &&
           kite->second.looseTarget == constellation->GetGUID();
}

HandlerPick PickConstellation(AlgalonEncounterState const& state, Player* bot, uint32 now)
{
    bool const gathering = Gathering(state, now);
    std::vector<Creature*> const units = ActiveConstellations(state, bot);
    auto const anyHeld = [bot](Creature* unit) { return unit->GetVictim() == bot; };
    auto const lowHeld = [&](Creature* unit) { return anyHeld(unit) && ConstellationLow(unit); };
    auto const free = [&](Creature* unit) { return !anyHeld(unit) && (gathering || ConstellationLow(unit)); };
    auto const first = [](Creature*) { return 0; };
    Creature* held = Lowest(units, anyHeld, first);
    Creature* heldLow = Lowest(units, lowHeld, first);
    Creature* loose = Lowest(units, free, [bot](Creature* unit) { return bot->GetExactDist2d(unit); });

    bool const spare = HoleToSpare(state, now);
    bool const kiting = !gathering && heldLow && spare;
    bool const kiteFirst = loose && kiting && HeldKitePossible(state, bot, now);
    std::optional<KeepPlan> const keep = held ? KeepSpot(state, bot, now) : std::nullopt;

    HandlerPick pick;
    bool keeping = false;
    if (keep && (keep->lined || ((!loose || kiteFirst) && !kiting)))
    {
        pick.unit = held;
        keeping = true;
    }
    else if (loose && !kiteFirst)
        pick.unit = loose;
    else if (kiting)
        pick.unit = heldLow;

    auto const kite = state.kiteHoleAssignments.find(bot->GetGUID());
    bool const keepKite = held && gathering &&
                          !(kite != state.kiteHoleAssignments.end() && IsRaidShelterHole(state, kite->second, now));
    pick.dropKite = (!pick.unit || keeping) && !keepKite;
    return pick;
}

bool OffTankTauntSafe(AlgalonEncounterState const& state, Player* bot, uint32 now)
{
    if ((!BigBangDueWithin(state, ULDUAR_ALGALON_OFFTANK_TAUNT_SECONDS, now) && state.healerFirst.IsEmpty()) ||
        !ClassTauntReady(AiOf(bot)) || AlgalonStaysOut(bot) || AlgalonTakesBossNow(bot))
        return false;

    Player* holder = GetAlgalonBossTank(bot);
    if (!holder || holder == bot || !state.swapPair.count(holder->GetGUID()) || IsAlgalonPhased(holder) ||
        holder->GetHealthPct() < ULDUAR_ALGALON_HOLDER_URGENT_PCT ||
        GetAlgalonPhasePunchStacks(holder) + 1 >= ULDUAR_ALGALON_PHASE_PUNCH_SWAP_STACKS)
        return false;

    return !state.disperser.IsEmpty() ||
           !BigBangDueWithin(state, ULDUAR_ALGALON_EARLY_SWAP_SECONDS, now + ULDUAR_ALGALON_TAUNT_COOLDOWN_MS);
}

Creature* OffTankConstellation(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    if (!state || state->constellations.empty() || !state->swapPair.count(bot->GetGUID()) ||
        state->handler == bot->GetGUID() || IsAlgalonPhased(bot) ||
        !OffTankTauntSafe(*state, bot, getMSTime()))
        return nullptr;

    Player* handler = FindGroupMember(bot->GetGroup(), state->handler);
    ObjectGuid const handlerPick = handler ? handler->GetTarget() : ObjectGuid::Empty;
    auto const onHealer = [&](Creature* unit)
    {
        Player* victim = HeldBy(unit);
        return unit->GetGUID() != handlerPick && victim && PlayerbotAI::IsHeal(victim) &&
               bot->GetExactDist(unit) <= ULDUAR_ALGALON_TAUNT_REACH &&
               std::none_of(state->holes.begin(), state->holes.end(), [&](AlgalonScanUnit const& hole)
                            { return SegmentDistance(*unit, *bot, hole.position) <
                                     ULDUAR_ALGALON_HOLE_PATH_CLEARANCE; });
    };
    return Lowest(ActiveConstellations(*state, bot), onHealer,
                  [bot](Creature* unit) { return bot->GetExactDist(unit); });
}

std::optional<Position> KiteLoose(AlgalonEncounterState const& state, Player* bot, Unit* constellation,
                                  AlgalonScanUnit const& hole, Position const& from, AlgalonKite& kite)
{
    if (!kite.hasSpot || constellation->GetExactDist2d(kite.spot) > ULDUAR_ALGALON_TAUNT_REACH)
    {
        std::optional<Position> const spot =
            KiteSpotNear(state, hole, AwayFrom(hole, from), ULDUAR_ALGALON_BLACK_HOLE_KITE_OFFSET);
        kite.hasSpot = spot.has_value();
        kite.spot = spot.value_or(kite.spot);
    }

    if (!kite.hasSpot)
        return std::nullopt;

    return ValidateFloorPoint(bot, kite.spot);
}

std::optional<Position> KiteHeld(AlgalonEncounterState const& state, Player* bot, std::vector<Creature*> const& held,
                                 AlgalonScanUnit const& hole, Position const& from, AlgalonKite& kite, uint32 now)
{
    float const away = AwayFrom(hole, from);
    auto const enter = [&kite, now](AlgalonKiteStage next)
    {
        kite.stage = next;
        kite.sinceMs = now;
        kite.hasSpot = false;
    };
    auto const moving = [&kite]
    { return kite.stage == AlgalonKiteStage::Stage || kite.stage == AlgalonKiteStage::Cross; };
    auto const lasted = [&kite, now](uint32 ms) { return getMSTimeDiff(kite.sinceMs, now) >= ms; };
    auto const casting = [](Creature* unit) { return unit->HasUnitState(UNIT_STATE_CASTING); };

    if (!kite.looseTarget.IsEmpty())
    {
        kite.looseTarget = ObjectGuid::Empty;
        kite.hasSpot = false;
    }

    if (kite.stage == AlgalonKiteStage::Stage)
    {
        float const dx = bot->GetPositionX() - hole.position.GetPositionX();
        float const dy = bot->GetPositionY() - hole.position.GetPositionY();
        float const out = std::hypot(dx, dy);
        if (out >= ULDUAR_ALGALON_KITE_MIN_OFFSET && out <= ULDUAR_ALGALON_KITE_STAGE_OFFSET &&
            dx * std::cos(away) + dy * std::sin(away) >= out * 0.5f)
            enter(AlgalonKiteStage::Cross);
    }

    if (kite.stage == AlgalonKiteStage::Parked && lasted(ULDUAR_ALGALON_KITE_RETRY_MS) &&
        std::any_of(held.begin(), held.end(), [&](Creature* unit)
                    { return bot->GetExactDist2d(unit) <= ULDUAR_ALGALON_KITE_BESIDE &&
                             hole.position.GetExactDist2d(unit) > ULDUAR_ALGALON_CONSTELLATION_EAT_RADIUS; }))
        enter(AlgalonKiteStage::Stage);

    if (moving() && lasted(ULDUAR_ALGALON_KITE_STALL_MS))
        return std::nullopt;

    if (kite.stage == AlgalonKiteStage::Wait &&
        (std::all_of(held.begin(), held.end(), casting) ||
         (lasted(ULDUAR_ALGALON_KITE_WAIT_MS) && std::any_of(held.begin(), held.end(), casting))))
        enter(AlgalonKiteStage::Cross);

    if (!kite.hasSpot)
    {
        bool const staging = kite.stage == AlgalonKiteStage::Stage || kite.stage == AlgalonKiteStage::Wait;
        std::optional<Position> const spot = KiteSpotNear(
            state, hole, staging ? hole.position.GetAngle(&from) : away,
            staging ? ULDUAR_ALGALON_KITE_STAGE_OFFSET : ULDUAR_ALGALON_BLACK_HOLE_KITE_OFFSET);
        if (!spot)
            return std::nullopt;

        kite.spot = *spot;
        kite.hasSpot = true;
    }

    if (moving() && bot->GetExactDist2d(kite.spot) <= ULDUAR_ALGALON_SLOT_TOLERANCE)
    {
        enter(kite.stage == AlgalonKiteStage::Stage ? AlgalonKiteStage::Wait : AlgalonKiteStage::Parked);
        kite.hasSpot = true;
    }

    Position const spot = ValidateFloorPoint(bot, kite.spot);
    if (moving() && spot.GetExactDist2d(kite.spot) > ULDUAR_ALGALON_SLOT_TOLERANCE)
    {
        RefuseAlgalonKiteHole(bot, hole.guid);
        return std::nullopt;
    }

    return spot;
}

std::optional<Position> KiteSpot(Player* bot, Unit* constellation)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return std::nullopt;

    uint32 const now = getMSTime();
    ObjectGuid const guid = bot->GetGUID();
    bool const loose = constellation->GetVictim() != bot;
    std::vector<Creature*> const held = HeldLow(*state, bot);
    Position const from = loose || held.empty() ? constellation->GetPosition()
                                                : Centre(held, constellation->GetPositionZ());

    auto const previous = state->kites.find(guid);
    bool const otherTarget =
        loose && (previous == state->kites.end() || previous->second.looseTarget != constellation->GetGUID());
    AlgalonScanUnit const* hole = LatchedKiteHole(*state, bot);
    if (hole && (otherTarget || !KiteableHole(*state, *hole, now)))
    {
        hole = nullptr;
        DropAlgalonKite(bot);
    }

    if (!hole)
    {
        hole = NearestKiteHole(*state, from, loose, now);
        if (!hole)
        {
            DropAlgalonKite(bot);
            return std::nullopt;
        }

        AlgalonKite fresh;
        fresh.sinceMs = now;
        if (loose)
            fresh.looseTarget = constellation->GetGUID();

        StartAlgalonKite(bot, hole->guid, fresh);
    }

    auto const current = state->kites.find(guid);
    AlgalonKite kite = current != state->kites.end() ? current->second : AlgalonKite();
    std::optional<Position> const spot = loose ? KiteLoose(*state, bot, constellation, *hole, from, kite)
                                               : KiteHeld(*state, bot, held, *hole, from, kite, now);
    if (spot)
        NoteAlgalonKite(bot, kite);
    else
        DropAlgalonKite(bot);

    return spot;
}

std::optional<Position> KiteBehind(Player* bot, Unit* constellation)
{
    AlgalonEncounterState const* state = FindState(bot);
    uint32 const now = getMSTime();
    if (!state || constellation->GetVictim() == bot || Gathering(*state, now) || !HoleToSpare(*state, now))
        return std::nullopt;

    std::optional<Position> const spot = KiteSpot(bot, constellation);
    if (!spot)
        return std::nullopt;

    if (constellation->GetExactDist2d(*spot) <= ULDUAR_ALGALON_TAUNT_REACH)
        return spot;

    DropAlgalonKite(bot);
    return std::nullopt;
}

std::optional<Position> KeepAside(Player* bot)
{
    AlgalonEncounterState const* state = HasJob<&AlgalonEncounterState::handler>(bot) ? FindState(bot) : nullptr;
    if (!state)
        return std::nullopt;

    uint32 const now = getMSTime();
    std::vector<Creature*> const units = ActiveConstellations(*state, bot);
    bool const held =
        std::any_of(units.begin(), units.end(), [bot](Creature* unit) { return unit->GetVictim() == bot; });
    std::optional<KeepPlan> const keep = held ? KeepSpot(*state, bot, now) : std::nullopt;
    if (!keep || (!keep->lined && !Gathering(*state, now) && HoleToSpare(*state, now) && !HeldLow(*state, bot).empty()))
        return std::nullopt;

    return keep->spot;
}

Creature* LooseDarkMatter(Player* bot)
{
    AlgalonEncounterState const* state = HasJob<&AlgalonEncounterState::handler>(bot) ? FindState(bot) : nullptr;
    if (!state)
        return nullptr;

    std::vector<Creature*> units;
    for (AlgalonScanUnit const& scanned : state->darkMatter)
        if (Creature* unit = Resolve(bot, scanned.guid))
            units.push_back(unit);

    return Lowest(units, [bot](Creature* unit) { return unit->GetVictim() != bot; },
                  [](Creature* unit) { return unit->GetVictim() ? unit->GetVictim()->GetHealthPct() : 100.0f; });
}

bool FreeToHandle(Player* bot)
{
    return !IsAlgalonPhased(bot) && AlgalonEngaged(bot) && !AlgalonBigBangCasting(bot);
}

bool StepAround(RaidTankAction& self, Player* bot, Position const& to)
{
    std::optional<Position> const next = AlgalonWalkAround(bot, to);
    if (!next)
        return false;

    ReleaseStalledWalk(bot);
    return self.Go(Stand{{next->GetPositionX(), next->GetPositionY()}, 0.0f, false, next->GetPositionZ()});
}
}

AlgalonTauntLine TauntLine(AlgalonEncounterState const& state, Player* bot, Unit const* constellation, uint32 now,
                           Position* side)
{
    std::vector<Position> const points = RaidShelterPoints(state, now);
    Position const from = constellation->GetPosition();
    if (!LineNearPoints(points, from, *bot, ULDUAR_ALGALON_HOLE_PATH_CLEARANCE))
        return AlgalonTauntLine::Clear;

    float closest = std::numeric_limits<float>::max();
    for (Position const& point : points)
        closest = std::min(closest, point.GetExactDist2d(from));

    float const lineKeep = std::clamp(closest - ULDUAR_ALGALON_TAUNT_LINE_SLACK,
                                      ULDUAR_ALGALON_HOLE_PATH_CLEARANCE + ULDUAR_ALGALON_TAUNT_LINE_SLACK,
                                      ULDUAR_ALGALON_HOLE_DETOUR_RADIUS);
    Unit* boss = Resolve(bot, state.boss);
    std::vector<Creature*> const held = HeldLow(state, bot);
    std::vector<Position> spots;
    for (float const reach : {ULDUAR_ALGALON_TAUNT_SPOT_NEAR, ULDUAR_ALGALON_TAUNT_SPOT_FAR})
        for (Position const& spot : RingAround(from, reach))
            spots.push_back(spot);

    auto const open = [&](Position const& spot)
    {
        return HandlerSpotClear(state, points, boss, spot, ULDUAR_ALGALON_HANDLER_HOLE_CLEARANCE) &&
               !LineNearPoints(points, from, spot, lineKeep) &&
               HeldLinesClear(held, points, spot, ULDUAR_ALGALON_HOLE_PATH_CLEARANCE);
    };
    Position const* pick = Cheapest(spots, [bot](Position const& spot) { return bot->GetExactDist2d(spot); }, open);
    if (pick && side)
        *side = *pick;

    return pick ? AlgalonTauntLine::Side : AlgalonTauntLine::Blocked;
}

Player* ElectHandler(Player* bot, AlgalonEncounterState const& state, std::vector<Player*> const& tanks)
{
    for (Player* tank : tanks)
        if (InFight(tank) && IsBot(tank) && !state.swapPair.count(tank->GetGUID()))
            return tank;

    Player* holder = GetAlgalonBossTank(bot);
    Player* keeper = holder && state.swapPair.count(holder->GetGUID()) ? holder : GetAlgalonPickupTank(bot);
    for (Player* tank : PairTanks(bot->GetGroup(), state))
        if (tank != keeper && InFight(tank) && IsBot(tank))
            return tank;

    return nullptr;
}

Creature* GetAlgalonHandlerConstellation(Player* bot)
{
    AlgalonEncounterState const* state = HasJob<&AlgalonEncounterState::handler>(bot) ? FindState(bot) : nullptr;
    if (!state)
        return nullptr;

    return PickConstellation(*state, bot, getMSTime()).unit;
}

void ReleaseKiteHoles(AlgalonEncounterState& state, Player* handler, uint32 now)
{
    std::vector<ObjectGuid> stale;
    for (auto const& kite : state.kiteHoleAssignments)
        if (kite.first != GuidOf(handler))
            stale.push_back(kite.first);

    if (handler && PickConstellation(state, handler, now).dropKite)
        stale.push_back(handler->GetGUID());

    for (ObjectGuid const& guid : stale)
        state.kiteHoleAssignments.erase(guid);
}

bool AlgalonHandlerKites(Player* bot)
{
    if (!AlgalonEngaged(bot) || !HasJob<&AlgalonEncounterState::handler>(bot) || AlgalonTakesBossNow(bot))
        return false;

    AlgalonEncounterState const* state = FindState(bot);
    Creature* constellation = GetAlgalonHandlerConstellation(bot);
    uint32 const now = getMSTime();
    return constellation &&
           (constellation->GetVictim() == bot || KitingBehind(*state, bot, constellation, now) ||
            TauntLine(*state, bot, constellation, now) != AlgalonTauntLine::Clear);
}

bool IsAlgalonConstellationTauntDue(Player* bot)
{
    Creature* constellation =
        FreeToHandle(bot) && !AlgalonTakesBossNow(bot) ? GetAlgalonHandlerConstellation(bot) : nullptr;
    return constellation && constellation->GetVictim() != bot;
}

bool TauntConstellation(RaidTankAction& self, Player* bot)
{
    Creature* constellation = GetAlgalonHandlerConstellation(bot);
    if (!constellation)
        return false;

    std::optional<Position> const behind = KiteBehind(bot, constellation);
    if (behind && bot->GetExactDist2d(*behind) > ULDUAR_ALGALON_SLOT_TOLERANCE)
        return StepAround(self, bot, *behind);

    AlgalonEncounterState const* state = FindState(bot);
    if (!behind && state && constellation->GetVictim() != bot)
    {
        Position side;
        AlgalonTauntLine const line = TauntLine(*state, bot, constellation, getMSTime(), &side);
        if (line != AlgalonTauntLine::Clear)
            return line == AlgalonTauntLine::Side && bot->GetExactDist2d(side) > ULDUAR_ALGALON_TAUNT_LINE_SLACK &&
                   StepAround(self, bot, side);
    }

    return CastClassTaunt(AiOf(bot), constellation) ||
           (!behind && CurrentTargetOf(bot) != constellation && self.Attack(constellation));
}

bool IsAlgalonOffTankTauntDue(Player* bot)
{
    return AlgalonEngaged(bot) && !AlgalonBigBangCasting(bot) && OffTankConstellation(bot);
}

bool TauntOffHealer(Player* bot)
{
    Creature* constellation = OffTankConstellation(bot);
    Unit* victim = constellation ? constellation->GetVictim() : nullptr;
    return victim && CastClassTaunt(AiOf(bot), constellation);
}

bool IsAlgalonDarkMatterTankDue(Player* bot) { return FreeToHandle(bot) && LooseDarkMatter(bot); }

bool TankDarkMatter(RaidTankAction& self, Player* bot)
{
    Creature* darkMatter = LooseDarkMatter(bot);
    return darkMatter && (CastClassTaunt(AiOf(bot), darkMatter) ||
                          (CurrentTargetOf(bot) != darkMatter && self.Attack(darkMatter)));
}

bool IsAlgalonConstellationKiteDue(Player* bot)
{
    Creature* constellation =
        FreeToHandle(bot) && !AlgalonTakesBossNow(bot) ? GetAlgalonHandlerConstellation(bot) : nullptr;
    return constellation && constellation->GetVictim() == bot;
}

bool KiteConstellation(RaidWalkAction& self, Player* bot, Position& walk)
{
    Creature* constellation = GetAlgalonHandlerConstellation(bot);
    if (!constellation)
        return false;

    std::optional<Position> spot = KeepAside(bot);
    if (!spot)
        spot = KiteSpot(bot, constellation);

    if (!spot || bot->GetExactDist2d(*spot) <= ULDUAR_ALGALON_SLOT_TOLERANCE)
        return false;

    std::optional<Position> const next = AlgalonWalkAround(bot, *spot);
    if (!next || AlgalonWalkMeetsDodge(bot, *next))
        return false;

    ReleaseStalledWalk(bot);
    DropForeignBooking(bot, walk, MovementPriority::MOVEMENT_COMBAT);
    if (!self.WalkTo(*next, MovementPriority::MOVEMENT_COMBAT, true))
        return false;

    walk = *next;
    return true;
}
}
