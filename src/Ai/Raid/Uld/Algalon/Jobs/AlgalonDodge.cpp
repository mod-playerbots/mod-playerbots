/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonDodge.h"
#include "AlgalonHide.h"
#include "AlgalonPositions.h"
#include "AlgalonState.h"
#include "Creature.h"
#include "LastMovementValue.h"
#include "Playerbots.h"
#include <algorithm>
#include <functional>

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
struct DodgeRule
{
    float markerClearance;
    float pathClearance;
};

constexpr DodgeRule DODGE_RULES[] = {
    {ULDUAR_ALGALON_COSMIC_SMASH_CLEARANCE, ULDUAR_ALGALON_HOLE_PATH_CLEARANCE},
    {ULDUAR_ALGALON_COSMIC_SMASH_MIN_CLEARANCE, ULDUAR_ALGALON_HOLE_PATH_CLEARANCE},
    {ULDUAR_ALGALON_COSMIC_SMASH_MIN_CLEARANCE, ULDUAR_ALGALON_FIELD_PATH_CLEARANCE},
    {ULDUAR_ALGALON_COSMIC_SMASH_MIN_CLEARANCE, 0.0f},
};

bool PathCrossesHole(Player* bot, Position const& to, float clearance)
{
    AlgalonEncounterState const* state = clearance > 0.0f ? FindState(bot) : nullptr;
    return state && HoleAcrossPath(*state, *bot, to, IsAlgalonPhased(bot), clearance);
}

std::vector<HazardCircle> DodgeHazards(Player* bot, float markerClearance)
{
    std::vector<HazardCircle> hazards;
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return hazards;

    for (AlgalonScanUnit const& marker : state->markers)
        hazards.emplace_back(marker.position, markerClearance);

    for (AlgalonScanUnit const& hole : state->holes)
        hazards.emplace_back(hole.position, ULDUAR_ALGALON_HOLE_EXIT_RADIUS);

    bool const phased = IsAlgalonPhased(bot);
    for (AlgalonScanUnit const& star : state->stars)
        if (StarDying(star) || (phased && star.underDying))
            hazards.emplace_back(star.position, ULDUAR_ALGALON_STAR_DYING_RADIUS);

    return hazards;
}

Position ClearSpot(Player* bot, float markerClearance, float pathClearance, Position const* prefer,
                   HazardSweepCache& sweep, std::function<bool(Position const&)> const& also = {})
{
    auto const reachable = [&](float x, float y)
    {
        Position const spot(x, y);
        return AlgalonSpotInRoom(spot) && (!also || also(spot)) && !PathCrossesHole(bot, spot, pathClearance);
    };
    return FindNearestPositionClearOfHazards(bot, DodgeHazards(bot, markerClearance),
                                             ULDUAR_ALGALON_DODGE_SEARCH_RADIUS, ULDUAR_ALGALON_SWEEP_STEP,
                                             ULDUAR_ALGALON_SWEEP_ANGLE_STEP, prefer, reachable, &sweep);
}

Creature* MeleeDodgeTarget(Player* bot)
{
    if (PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsTank(bot) || IsAlgalonPhased(bot))
        return nullptr;

    Creature* boss = FindAlgalon(bot);
    return CurrentTargetOf(bot) == boss ? boss : nullptr;
}

bool DodgeGoalHolds(Player* bot, AlgalonDodgeGoal const& goal)
{
    if (bot->GetExactDist2d(goal.spot) > ULDUAR_ALGALON_DODGE_SEARCH_RADIUS ||
        PathCrossesHole(bot, goal.spot, goal.pathClearance))
        return false;

    std::vector<HazardCircle> const hazards = DodgeHazards(bot, goal.markerClearance);
    return std::none_of(hazards.begin(), hazards.end(), [&goal](HazardCircle const& hazard)
                        { return hazard.first.GetExactDist2d(goal.spot) < hazard.second; });
}

Position SmashDodge(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    bool const keeps = state && !state->bigBangCasting;
    if (keeps)
    {
        auto const kept = state->dodgeGoals.find(bot->GetGUID());
        if (kept != state->dodgeGoals.end() && DodgeGoalHolds(bot, kept->second))
            return kept->second.spot;
    }

    DropAlgalonDodge(bot);

    AlgalonDodgeGoal goal{Position(), ULDUAR_ALGALON_COSMIC_SMASH_CLEARANCE, ULDUAR_ALGALON_HOLE_PATH_CLEARANCE};
    HazardSweepCache sweep;
    std::optional<Position> const anchor = GetAlgalonDodgeAnchor(bot);
    Position const* prefer = anchor ? &*anchor : nullptr;
    if (Creature* boss = prefer ? nullptr : MeleeDodgeTarget(bot))
    {
        Position const at = boss->GetPosition();
        float const reach = bot->GetMeleeRange(boss) - ULDUAR_ALGALON_MELEE_SPOT_INSET;
        goal.spot = ClearSpot(bot, goal.markerClearance, goal.pathClearance, &at, sweep,
                              [&at, reach](Position const& spot) { return at.GetExactDist2d(spot) <= reach; });
    }

    for (DodgeRule const& rule : DODGE_RULES)
    {
        if (goal.spot != Position())
            break;

        goal.spot = ClearSpot(bot, rule.markerClearance, rule.pathClearance, prefer, sweep);
        goal.markerClearance = rule.markerClearance;
        goal.pathClearance = std::max(rule.pathClearance, ULDUAR_ALGALON_FIELD_PATH_CLEARANCE);
    }

    if (keeps && goal.spot != Position())
        KeepAlgalonDodge(bot, goal);

    return goal.spot;
}

Position FieldExit(Player* bot)
{
    HazardSweepCache sweep;
    std::optional<Position> const anchor = GetAlgalonSlotAnchor(bot);
    Position const* prefer = anchor ? &*anchor : nullptr;
    for (float const pathClearance : {ULDUAR_ALGALON_HOLE_PATH_CLEARANCE, ULDUAR_ALGALON_FIELD_PATH_CLEARANCE, 0.0f})
    {
        Position const clear =
            ClearSpot(bot, ULDUAR_ALGALON_COSMIC_SMASH_TRIGGER_RADIUS, pathClearance, prefer, sweep);
        if (clear != Position())
            return clear;
    }

    return Position();
}

bool UnderStarNear(Player* bot, float radius)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && std::any_of(state->stars.begin(), state->stars.end(), [bot, radius](AlgalonScanUnit const& star)
                                { return star.underDying && bot->GetExactDist2d(star.position) < radius; });
}
}

bool AlgalonCosmicSmashThreatens(Player* bot)
{
    return !IsAlgalonPhased(bot) &&
           AlgalonCosmicSmashMarkerNear(bot, *bot, ULDUAR_ALGALON_COSMIC_SMASH_TRIGGER_RADIUS);
}

bool AlgalonDyingStarThreatens(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    return state && !IsAlgalonPhased(bot) && DyingStarNear(*state, *bot, ULDUAR_ALGALON_STAR_DYING_RADIUS);
}

bool AlgalonCosmicSmashMarkerNear(Player* bot, Position const& spot, float radius)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && std::any_of(state->markers.begin(), state->markers.end(), [&](AlgalonScanUnit const& marker)
                                { return spot.GetExactDist2d(marker.position) <= radius; });
}

bool AlgalonSmashHoldsGround(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && !IsAlgalonPhased(bot) &&
           (AlgalonCosmicSmashMarkerNear(bot, *bot, ULDUAR_ALGALON_COSMIC_SMASH_HOLD_RADIUS) ||
            DyingStarNear(*state, *bot, ULDUAR_ALGALON_STAR_DYING_HOLD_RADIUS));
}

bool AlgalonWalkMeetsDodge(Player* bot, Position const& to)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || IsAlgalonPhased(bot))
        return false;

    auto const enters = [&](AlgalonScanUnit const& unit, float threatens, float beside)
    {
        float const from = bot->GetExactDist2d(unit.position);
        return from > threatens && from <= beside && SegmentDistance(*bot, to, unit.position) <= threatens;
    };
    return std::any_of(state->markers.begin(), state->markers.end(), [&](AlgalonScanUnit const& marker)
                       { return enters(marker, ULDUAR_ALGALON_COSMIC_SMASH_TRIGGER_RADIUS,
                                       ULDUAR_ALGALON_COSMIC_SMASH_HOLD_RADIUS); }) ||
           std::any_of(state->stars.begin(), state->stars.end(), [&](AlgalonScanUnit const& star)
                       { return StarDying(star) && enters(star, ULDUAR_ALGALON_STAR_DYING_RADIUS,
                                                          ULDUAR_ALGALON_STAR_DYING_HOLD_RADIUS); });
}

bool AlgalonWalkEntersField(Player* bot, Position const& to, float standClearance)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state)
        return false;

    bool const phased = IsAlgalonPhased(bot);
    auto const enters = [&](AlgalonScanUnit const& hole)
    {
        return hole.position.GetExactDist2d(to) < standClearance ||
               (phased && bot->GetExactDist2d(hole.position) >= ULDUAR_ALGALON_HOLE_EXIT_RADIUS &&
                SegmentDistance(*bot, to, hole.position) < ULDUAR_ALGALON_HOLE_EXIT_RADIUS);
    };
    return std::any_of(state->holes.begin(), state->holes.end(), enters) ||
           HoleAcrossPath(*state, *bot, to, false, ULDUAR_ALGALON_FIELD_PATH_CLEARANCE);
}

std::optional<Position> AlgalonWalkAround(Player* bot, Position const& to)
{
    AlgalonEncounterState const* state = FindState(bot);
    AlgalonScanUnit const* hole = state ? HoleAcrossPath(*state, *bot, to, IsAlgalonPhased(bot)) : nullptr;
    Position next = to;
    if (hole && !FindHoleDetour(bot, *state, *hole, to, next))
        return std::nullopt;

    return next;
}

bool IsAlgalonCosmicSmashDue(Player* bot)
{
    if (!AlgalonEngaged(bot))
        return false;

    bool const smash = AlgalonCosmicSmashThreatens(bot);
    bool const star = !smash && AlgalonDyingStarThreatens(bot);
    if (smash || star)
        return true;

    DropAlgalonDodge(bot);
    return false;
}

bool DodgeSmash(RaidWalkAction& self, Player* bot, Position& walk)
{
    if (ReleaseStalledWalk(bot))
        DropAlgalonDodge(bot);

    Position const clear = SmashDodge(bot);
    if (clear == Position())
        return false;

    self.BreakPinningCast();
    LastMovement const& last = Booking(bot);
    if (last.msTime && AlgalonHiderInCast(bot) && !AlgalonShouldRunForShelter(bot) &&
        AlgalonWalkMeetsSmash(bot, last.lastMoveShort))
        DropForeignBooking(bot, walk, MovementPriority::MOVEMENT_FORCED);

    if (!self.WalkTo(clear, MovementPriority::MOVEMENT_FORCED, true))
        return clear == walk && bot->isMoving();

    walk = clear;
    return true;
}

bool IsAlgalonLeaveBlackHoleDue(Player* bot)
{
    if (!AlgalonEngaged(bot))
        return false;

    if (IsAlgalonPhased(bot))
        return AlgalonHoleNear(bot, ULDUAR_ALGALON_HOLE_EXIT_RADIUS) ||
               UnderStarNear(bot, ULDUAR_ALGALON_STAR_DYING_RADIUS);

    return !AlgalonBigBangCasting(bot) && AlgalonHoleNear(bot, ULDUAR_ALGALON_SHELTER_RADIUS);
}

bool LeaveBlackHole(RaidWalkAction& self, Player* bot, Position& walk)
{
    Position const clear = FieldExit(bot);
    if (clear == Position())
        return false;

    self.BreakPinningCast();
    ReleaseStalledWalk(bot);
    DropForeignBooking(bot, walk, MovementPriority::MOVEMENT_FORCED);
    if (!self.WalkTo(clear, MovementPriority::MOVEMENT_FORCED, true))
        return bot->isMoving();

    walk = clear;
    return true;
}
}
