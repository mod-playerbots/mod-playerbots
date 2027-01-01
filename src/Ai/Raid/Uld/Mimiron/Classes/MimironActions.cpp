/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironActions.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "MimironDodges.h"
#include "MimironHazards.h"
#include "MimironState.h"
#include "MimironWedge.h"
#include "Playerbots.h"
#include <algorithm>
#include <cmath>
#include <tuple>

namespace UldMimiron
{
namespace
{
constexpr float FAN_ROUNDING = 0.001f;

struct Landing
{
    Position at;
    bool exact;
};

struct FarSpot
{
    Landing landing;
    float gap;
};

struct FleeScreens
{
    std::optional<MimironSector> sector;
    std::optional<MimironSector> clump;
    std::vector<Point> chassis;
    float holderRadius;
};

std::vector<float> Fan(float sweep)
{
    std::vector<float> offsets = {0.0f};
    for (float delta = ULDUAR_MIMIRON_FLEE_FAN_STEP; delta <= sweep + FAN_ROUNDING;
         delta += ULDUAR_MIMIRON_FLEE_FAN_STEP)
        offsets.insert(offsets.end(), {delta, -delta});

    return offsets;
}

Landing LandAhead(Player* bot, float angle, float yards)
{
    Point const to = Ahead(At(bot), angle, yards);
    float x = to.x;
    float y = to.y;
    float z = bot->GetPositionZ();
    if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                        bot->GetPositionZ(), x, y, z))
        return {Level(bot, to), false};

    return {Position(x, y, z), true};
}

bool OffRoomFloor(Landing const& landing) { return landing.exact && !OnRoomFloor(landing.at); }

float RunSeconds(Player* bot, float yards)
{
    float const speed = bot->GetSpeed(MOVE_RUN);
    return speed > 0.0f ? yards / speed : 0.0f;
}

bool GainsGround(Player* bot, MimironFlee const& flee, Point at)
{
    return Distance(flee.from, at) > Distance(flee.from, At(bot));
}

bool FallsShort(Player* bot, Point at, float hop)
{
    return Distance(At(bot), at) < hop * ULDUAR_MIMIRON_FLEE_MIN_PROGRESS_PCT;
}

bool Refused(Player* bot, MimironFlee const& flee, FleeScreens const& screens, Landing const& landing, float hop,
             bool mineClearWalk)
{
    Unit* const vx001 = ViewOf(bot).vx001;
    MimironFloor const& floor = FloorOf(bot);
    Point const from = At(bot);
    Point const at = PointOf(landing.at);
    float const travel = RunSeconds(bot, hop);

    if (OffRoomFloor(landing) || FallsShort(bot, at, hop) || !GainsGround(bot, flee, at))
        return true;

    if (!MineSafe(floor, at) || (mineClearWalk && !LegMineSafe(from, floor, at)) ||
        !BarrageSafe(vx001, BarrageOf(bot), at, travel))
        return true;

    if (!flee.allowFire && (flee.relaxed ? BurningAt(floor, at) : !FireSafe(floor, at)))
        return true;

    if (!BombSafe(floor, at) || !BlastSafe(bot, floor, at) || !RocketSafe(floor, at) ||
        !LegRocketSafe(from, floor, at))
        return true;

    if ((!flee.relaxed || travel < ULDUAR_MIMIRON_RAPID_BURST_SECONDS) && InSector(vx001, BurstOf(bot), at))
        return true;

    if (InSector(vx001, screens.sector, at) || InSector(vx001, screens.clump, at))
        return true;

    if (!ShockSafe(floor, at) || LegHits(from, screens.chassis, ULDUAR_MIMIRON_SHOCK_BLAST_SAFE_DIST, at) ||
        !HolderSafe(screens.holderRadius, at))
        return true;

    return !FireBotSafe(bot, floor, at, flee.sirenScreen ? ULDUAR_MIMIRON_FIREBOT_SIREN_STAND : 0.0f,
                        ULDUAR_MIMIRON_FIREBOT_SPRAY_STAND_HALF_WIDTH) ||
           (mineClearWalk && !PathMineSafe(bot, floor, landing.at));
}

bool OnSafeLeg(Player* bot, MimironFlee const& flee, FleeScreens const& screens, bool mineClearWalk)
{
    MimironMine const* mine = MineOf(bot);
    if (!mine || !mine->escapeBookingMs || mine->escapeBookingMs != LastMoveMs(bot) || !bot->isMoving())
        return false;

    float const left = Distance(At(bot), PointOf(mine->escapeTo));
    return !Refused(bot, flee, screens, {mine->escapeTo, false}, left, mineClearWalk);
}
}

bool MidCast(Player* bot) { return bot->IsNonMeleeSpellCast(false, false, true); }

uint32 LastMoveMs(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return AI_VALUE(LastMovement&, "last movement").msTime;
}

bool MimironMover::Execute(Event /*event*/)
{
    _repeats = false;
    return _standing.Give(bot,
                          [this]
                          {
                              bool const given = _move(*this, bot);
                              if (!_repeats)
                                  _standing.Forget();

                              return given;
                          });
}

MoveOutcome MimironMover::Order(Position const& to, MovementPriority priority)
{
    MoveOutcome const outcome = TryMoveTo(bot->GetMapId(), to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(),
                                          false, false, false, true, priority, true);
    _repeats = outcome == MoveOutcome::Duplicate;
    return outcome;
}

bool MimironMover::Leg(Position const& to, MovementPriority priority)
{
    return Order(to, priority) == MoveOutcome::Issued;
}

MoveOutcome MimironMover::TryLeg(Position const& to) { return Order(to, MovementPriority::MOVEMENT_COMBAT); }

MoveOutcome MimironFighter::TryLeg(Position const& to)
{
    return TryMoveTo(bot->GetMapId(), to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(), false, false, false,
                     true, MovementPriority::MOVEMENT_COMBAT, true);
}

bool MimironMover::Flee(MimironFlee const& flee)
{
    if (flee.distance <= 0.0f)
        return false;

    if (flee.interrupt)
        bot->CastStop();

    UpdateMovementState();
    if (!IsMovingAllowed() || IsWaitingForLastMove(flee.priority))
        return false;

    FleeScreens screens;
    screens.holderRadius = HolderRadius(bot);
    if (Unit* mkII = flee.frostBomb ? Phase4MkII(bot) : nullptr)
        screens.chassis.push_back(At(mkII));

    if (flee.sectorScreen)
        screens.sector = OtherGroupSector(bot);

    if (flee.sectorScreen && flee.clumpScreen)
        screens.clump = flee.frostBomb ? ClumpBandSector(bot) : OtherClumpSector(bot);

    float const away = Bearing(flee.from, At(bot));
    float const started = Distance(flee.from, At(bot));
    float const fanMax = ULDUAR_MIMIRON_FLEE_FAN_MAX;
    float const centre = flee.toward ? std::clamp(Turn(*flee.toward - away), -fanMax, fanMax) : 0.0f;
    float const widest = flee.frostBomb ? ULDUAR_MIMIRON_FROST_BOMB_FAN_MAX : fanMax;
    auto const hop = [&](Landing const& to)
    {
        if (TryMoveTo(bot->GetMapId(), to.at.GetPositionX(), to.at.GetPositionY(), to.at.GetPositionZ(), false, false,
                      true, to.exact, flee.priority) != MoveOutcome::Issued)
            return false;

        if (flee.keepsLeg)
            NoteMimironEscape(bot, to.at, LastMoveMs(bot));

        return true;
    };

    for (bool const mineClearWalk : {true, false})
    {
        if (mineClearWalk && FloorOf(bot).mines.empty())
            continue;

        if (flee.keepsLeg && OnSafeLeg(bot, flee, screens, mineClearWalk))
            return true;

        std::vector<FarSpot> farSpots;
        for (float const offset : Fan(flee.toward ? 2.0f * fanMax : fanMax))
        {
            float const offAway = centre + offset;
            if (std::fabs(offAway) > widest + FAN_ROUNDING)
                continue;

            float yards = flee.distance;
            if (flee.clearRadius > 0.0f)
            {
                float const leg = started * std::sin(offAway);
                float const disc = flee.clearRadius * flee.clearRadius - leg * leg;
                yards = disc > 0.0f ? std::sqrt(disc) - started * std::cos(offAway) : 0.0f;
                if (yards <= 0.0f)
                    continue;
            }

            Landing const landing = LandAhead(bot, away + offAway, yards);
            if (Refused(bot, flee, screens, landing, yards, mineClearWalk))
                continue;

            if (flee.farFrom)
            {
                Point const muzzle = At(ViewOf(bot).vx001);
                farSpots.push_back({landing, std::fabs(Turn(Bearing(muzzle, PointOf(landing.at)) - *flee.farFrom))});
                continue;
            }

            if (hop(landing))
                return true;
        }

        std::ranges::stable_sort(farSpots, std::greater(), &FarSpot::gap);
        for (FarSpot const& spot : farSpots)
            if (hop(spot.landing))
                return true;
    }

    if (flee.relaxed || flee.farFrom)
        return false;

    MimironFlee next = flee;
    if (flee.frostBomb && (screens.clump || screens.sector))
    {
        next.fallback = MimironFallback::None;
        next.relaxed = true;
        if (Flee(next))
            return true;
    }

    next.clumpScreen = false;
    if (flee.frostBomb && screens.clump)
    {
        next.farFrom = OtherClumpSector(bot)->centre;
        for (bool const relaxed : {false, true})
        {
            next.relaxed = relaxed;
            if (Flee(next))
                return true;
        }
    }
    else if (screens.clump)
        return Flee(next);

    if (screens.sector)
    {
        next = flee;
        next.sectorScreen = false;
        if (flee.frostBomb)
            next.toward = screens.sector->centre + RAID_PI;

        return Flee(next);
    }

    if (flee.fallback != MimironFallback::None)
        return FallBack(flee, screens.holderRadius);

    return false;
}

bool MimironMover::FallBack(MimironFlee const& flee, float holderRadius)
{
    MimironFloor const& floor = FloorOf(bot);
    auto const safe = [&](Point at)
    {
        return ShockSafe(floor, at) && BombSafe(floor, at) && RocketSafe(floor, at) &&
               BarrageSafe(ViewOf(bot).vx001, BarrageOf(bot), at, RunSeconds(bot, flee.distance)) &&
               !InSpray(floor, at, ULDUAR_MIMIRON_FIREBOT_SPRAY_HALF_WIDTH) && HolderSafe(holderRadius, at);
    };
    if (flee.fallback == MimironFallback::LeastBurn)
        return FleeThroughLeastFire(flee, safe);

    Point const straight = Ahead(At(bot), Bearing(flee.from, At(bot)), flee.distance);
    if (!safe(straight))
        return false;

    if (flee.fallback == MimironFallback::OnFloor)
        return FanOnFloor(flee.from, flee.distance);

    return MoveTo(bot->GetMapId(), straight.x, straight.y, bot->GetPositionZ(), false, false, true, false,
                  flee.priority);
}

bool MimironMover::FanOnFloor(Point from, float distance)
{
    for (float const offset : Fan(0.5f * RAID_PI))
    {
        Landing const landing = LandAhead(bot, Bearing(from, At(bot)) + offset, distance);
        if (!OffRoomFloor(landing) &&
            MoveTo(bot->GetMapId(), landing.at.GetPositionX(), landing.at.GetPositionY(), landing.at.GetPositionZ(),
                   false, false, true, landing.exact, MovementPriority::MOVEMENT_COMBAT))
            return true;
    }

    return false;
}

bool MimironMover::FleeThroughLeastFire(MimironFlee const& flee, std::function<bool(Point)> const& safe)
{
    struct Spot
    {
        Landing landing;
        std::tuple<bool, uint32, bool, float> cost;
    };

    MimironFloor const& floor = FloorOf(bot);
    std::vector<Spot> spots;
    for (float const offAway : Fan(ULDUAR_MIMIRON_FLEE_FAN_MAX))
    {
        Landing const landing = LandAhead(bot, Bearing(flee.from, At(bot)) + offAway, flee.distance);
        Point const at = PointOf(landing.at);
        if (OffRoomFloor(landing) || FallsShort(bot, at, flee.distance) || !GainsGround(bot, flee, at) || !safe(at))
            continue;

        float clearance = ULDUAR_MIMIRON_FLAMES_RADIUS;
        for (Point const flame : floor.flames)
            clearance = std::min(clearance, Distance(at, flame));

        spots.push_back({landing,
                         {!BlastSafe(bot, floor, at) || InSector(ViewOf(bot).vx001, BurstOf(bot), at),
                          CountNear(floor.flames, at, ULDUAR_MIMIRON_FLAMES_BURN_RADIUS), !MineSafe(floor, at),
                          -clearance}});
    }

    std::ranges::stable_sort(spots, {}, &Spot::cost);
    for (Spot const& spot : spots)
    {
        Position const& at = spot.landing.at;
        if (TryMoveTo(bot->GetMapId(), at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), false, false, true,
                      spot.landing.exact, flee.priority) == MoveOutcome::Issued)
            return true;
    }

    return false;
}

bool MimironMover::Toward(Point to, MimironFlee flee)
{
    flee.from = {2.0f * bot->GetPositionX() - to.x, 2.0f * bot->GetPositionY() - to.y};
    flee.distance = Distance(At(bot), to);
    return Flee(flee);
}
}
