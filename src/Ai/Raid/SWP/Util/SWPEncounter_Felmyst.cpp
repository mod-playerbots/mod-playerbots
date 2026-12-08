/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPEncounter_Felmyst.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "SWPInstanceState.h"
#include "SWPShared.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <optional>

using namespace EncounterHelpers;

namespace SwpHelpers
{

namespace
{

GuidVector const& GetDemonicVapors(Player* player)
{
    return GetInstanceObjectList(
        SwpState(player->GetInstanceId()).felmystDemonicVapors, DEMONIC_VAPOR_CACHE_INTERVAL_MS,
        player, FindFelmystDemonicVaporGuids);
}

Creature* GetLivingCreature(Player* player, ObjectGuid const& guid)
{
    Creature* creature = ObjectAccessor::GetCreature(*player, guid);
    return creature && creature->IsAlive() ? creature : nullptr;
}

bool IsNearDemonicVaporHazard(
    float positionX, float positionY, std::vector<Creature*> const& hazards, float clearance)
{
    for (Creature* hazard : hazards)
    {
        if (hazard->GetExactDist2d(positionX, positionY) < clearance)
            return true;
    }

    return false;
}

Position GetGroundStackCenter(Player* bot, Unit& felmyst, FelmystGroundStack stack)
{
    float angle = GetFelmystFrontAngle(bot, felmyst);
    float distance = FELMYST_SIDE_STACK_DISTANCE;
    if (stack == FelmystGroundStack::Back)
    {
        angle += M_PI;
        distance = FELMYST_BACK_STACK_DISTANCE;
    }
    else
        angle += stack == FelmystGroundStack::Left ? M_PI_2 : -M_PI_2;

    return Position(
        felmyst.GetPositionX() + distance * std::cos(angle),
        felmyst.GetPositionY() + distance * std::sin(angle), felmyst.GetPositionZ());
}

bool TryGetFlightDestination(Unit* felmyst, Position& destination)
{
    if (!felmyst)
        return false;

    float destinationX = 0.0f;
    float destinationY = 0.0f;
    float destinationZ = 0.0f;

    if (!felmyst->GetMotionMaster()->GetDestination(destinationX, destinationY, destinationZ))
        return false;

    destination = Position{ destinationX, destinationY, destinationZ };
    return true;
}

void ClearFelmystAirPhaseState(FelmystEncounterState& state)
{
    state.takeoffMs = 0;
    state.airPhaseEnd = FelmystAirEnd::None;
    state.demonicVaporCount = 0;
    state.firstDemonicVaporTargetGuid = ObjectGuid::Empty;
    state.laneReadThisPhase = false;
    state.fogOfCorruption = FogOfCorruptionState{};
    state.fogBreath = FogBreathState{};
}

FogLocation GetFogLocationFromLanePointIndex(uint8 laneIndex, bool useLeftPoint)
{
    switch (laneIndex)
    {
        case 0:
            return useLeftPoint ? FogLocation::LeftTop : FogLocation::RightTop;
        case 1:
            return useLeftPoint ? FogLocation::LeftMiddle : FogLocation::RightMiddle;
        case 2:
            return useLeftPoint ? FogLocation::LeftBottom : FogLocation::RightBottom;
        default:
            return FogLocation::None;
    }
}

FogLocation GetFogLocationFromPosition(Position const& position)
{
    float bestDistance = FELMYST_LOCATION_MATCH_DISTANCE;
    FogLocation bestLocation = FogLocation::None;

    auto const consider = [&](Position const& point, FogLocation location)
    {
        float const distance = point.GetExactDist2d(position);
        if (distance <= bestDistance)
        {
            bestDistance = distance;
            bestLocation = location;
        }
    };

    consider(FOG_LEFT_SIDE, FogLocation::LeftSide);
    consider(FOG_RIGHT_SIDE, FogLocation::RightSide);
    for (uint8 laneIndex = 0; laneIndex < FOG_LEFT_LANES.size(); ++laneIndex)
    {
        consider(FOG_LEFT_LANES[laneIndex], GetFogLocationFromLanePointIndex(laneIndex, true));
        consider(FOG_RIGHT_LANES[laneIndex], GetFogLocationFromLanePointIndex(laneIndex, false));
    }

    return bestLocation;
}

FogLane GetFogLaneFromLocation(FogLocation location)
{
    switch (location)
    {
        case FogLocation::LeftTop:
        case FogLocation::RightTop:
            return FogLane::Top;
        case FogLocation::LeftMiddle:
        case FogLocation::RightMiddle:
            return FogLane::Middle;
        case FogLocation::LeftBottom:
        case FogLocation::RightBottom:
            return FogLane::Bottom;
        default:
            return FogLane::None;
    }
}

FogLocation GetDestinationFogLocation(Unit* felmyst)
{
    Position destination;
    if (!TryGetFlightDestination(felmyst, destination))
        return FogLocation::None;

    return GetFogLocationFromPosition(destination);
}

bool IsBreathingFog(Unit* felmyst)
{
    return felmyst->HasAura(Id(SwpSpells::SPELL_FELMYST_SPEED_BURST));
}

bool IsFogSideLocation(FogLocation location)
{
    return location == FogLocation::LeftSide || location == FogLocation::RightSide;
}

// A breath is counted once Felmyst, at the far end of its lane, turns for that end's side point.
void AdvanceFelmystFogBreathTracker(Unit* felmyst, FogBreathState& tracker)
{
    if (IsFelmystLanding(felmyst))
    {
        tracker = FogBreathState{};
        return;
    }

    FogLocation const currentLocation = GetFogLocationFromPosition(*felmyst);
    FogLane const currentLane = GetFogLaneFromLocation(currentLocation);

    FogLocation const destinationLocation = GetDestinationFogLocation(felmyst);
    FogLane const destinationLane = GetFogLaneFromLocation(destinationLocation);

    FogLocation const previousDestinationLocation = tracker.lastDestinationLocation;
    FogLane const previousDestinationLane = GetFogLaneFromLocation(previousDestinationLocation);

    if (IsBreathingFog(felmyst))
        tracker.armedBreathLane = destinationLane != FogLane::None ? destinationLane : currentLane;

    if (destinationLocation != FogLocation::None &&
        destinationLocation != previousDestinationLocation)
    {
        if (tracker.armedBreathLane != FogLane::None &&
            previousDestinationLane == tracker.armedBreathLane &&
            IsFogSideLocation(destinationLocation))
        {
            ++tracker.completedBreathCount;
            tracker.lastCompletedLane = tracker.armedBreathLane;
            tracker.armedBreathLane = FogLane::None;

            if (tracker.completedBreathCount >= FOG_BREATHS_PER_AIR_PHASE)
                tracker.thirdBreathCompletedMs = getMSTime();
        }

        tracker.lastDestinationLocation = destinationLocation;
    }
}

void AdvanceFelmystFogTracker(Unit* felmyst, FelmystEncounterState& state)
{
    uint32 const now = getMSTime();
    constexpr uint32 fogWindupGraceMs = 7 * IN_MILLISECONDS;
    constexpr uint32 fogRecoveryGraceMs = 2500;

    FogOfCorruptionState& tracker = state.fogOfCorruption;

    FogLocation const currentLocation = GetFogLocationFromPosition(*felmyst);
    FogLocation const destinationLocation = GetDestinationFogLocation(felmyst);
    FogLane const currentLane = GetFogLaneFromLocation(currentLocation);
    FogLane const destinationLane = GetFogLaneFromLocation(destinationLocation);

    auto const readLane = [&](FogLane lane)
    {
        tracker.lane = lane;
        tracker.phase = FogPhase::Windup;
        tracker.phaseStartMs = now;
        tracker.phaseGraceMs = fogWindupGraceMs;
        state.laneReadThisPhase = true;
    };

    if (currentLane != FogLane::None)
    {
        readLane(currentLane);
        return;
    }

    if (IsBreathingFog(felmyst))
    {
        if (tracker.lane == FogLane::None)
            return;

        tracker.phase = FogPhase::Breath;
        tracker.phaseStartMs = now;
        tracker.phaseGraceMs = fogRecoveryGraceMs;
        return;
    }

    // Felmyst's flight destination gives the lane as soon as she leaves the side point, since she
    // is flying to the start of the lane she will breathe down.
    if (destinationLane != FogLane::None &&
        felmyst->GetExactDist2d(FOG_LEFT_SIDE) >= FELMYST_LANE_READ_DISTANCE &&
        felmyst->GetExactDist2d(FOG_RIGHT_SIDE) >= FELMYST_LANE_READ_DISTANCE)
    {
        readLane(destinationLane);
        return;
    }

    bool const atSide =
        IsFogSideLocation(currentLocation) || IsFogSideLocation(destinationLocation);
    if (tracker.phase != FogPhase::None && tracker.lane != FogLane::None &&
        getMSTimeDiff(tracker.phaseStartMs, now) < tracker.phaseGraceMs)
    {
        if (tracker.phase != FogPhase::Windup || atSide)
            tracker.phase = FogPhase::Recovery;

        return;
    }

    tracker = FogOfCorruptionState{};
}

bool IsNearFelmystCrate(float positionX, float positionY)
{
    return DEAD_SCAR_CRATE_POSITION.GetExactDist2d(positionX, positionY) < FELMYST_CRATE_CLEARANCE;
}

// The direction straight across a lane's threshold line toward its safe side, as a 1 yd step.
bool TryGetFogSafeDirection(FogLane lane, float& directionX, float& directionY)
{
    if (lane == FogLane::None)
        return false;

    FogSafeThreshold const& threshold = FOG_SAFE_THRESHOLDS[static_cast<uint8>(lane)];
    float const alongX = threshold.b.GetPositionX() - threshold.a.GetPositionX();
    float const alongY = threshold.b.GetPositionY() - threshold.a.GetPositionY();
    float const length = std::hypot(alongX, alongY);
    directionX = (threshold.safeSideIsNorth ? -alongY : alongY) / length;
    directionY = (threshold.safeSideIsNorth ? alongX : -alongX) / length;
    return true;
}

// Negative on the danger side. The line runs on past both its ends, so a position beyond an end
// is still measured.
float GetDistancePastFogThreshold(float positionX, float positionY, FogLane lane)
{
    float directionX = 0.0f;
    float directionY = 0.0f;
    if (!TryGetFogSafeDirection(lane, directionX, directionY))
        return std::numeric_limits<float>::lowest();

    Position const& a = FOG_SAFE_THRESHOLDS[static_cast<uint8>(lane)].a;
    return (positionX - a.GetPositionX()) * directionX +
        (positionY - a.GetPositionY()) * directionY;
}

FelmystEncounterState const* GetFelmystAirborneState(Unit* felmyst)
{
    if (!felmyst || !felmyst->IsFlying())
        return nullptr;

    return FindFelmystState(felmyst->GetInstanceId());
}

bool IsPostThirdBreathWindowOpen(FogBreathState const& tracker)
{
    return tracker.completedBreathCount >= FOG_BREATHS_PER_AIR_PHASE &&
        tracker.lastCompletedLane != FogLane::None &&
        getMSTimeDiff(tracker.thirdBreathCompletedMs, getMSTime()) < FOG_THIRD_BREATH_WINDOW_MS;
}

} // end anonymous namespace

GuidVector FindFelmystDemonicVaporGuids(Player* player)
{
    return FindCreatureGuidsAround(
        player, DEAD_SCAR_CENTER, DEMONIC_VAPOR_SEARCH_RADIUS,
        { Id(SwpNpcs::NPC_DEMONIC_VAPOR), Id(SwpNpcs::NPC_DEMONIC_VAPOR_TRAIL) });
}

std::vector<Creature*> GetDemonicVaporHazards(Player* player)
{
    GuidVector const& guids = GetDemonicVapors(player);

    std::vector<Creature*> hazards;
    hazards.reserve(guids.size());

    for (ObjectGuid const& guid : guids)
    {
        if (guid.GetEntry() == Id(SwpNpcs::NPC_DEMONIC_VAPOR))
        {
            Creature* beam = GetLivingCreature(player, guid);
            if (beam && beam->GetSummonerGUID() != player->GetGUID())
                hazards.push_back(beam);
        }
        else if (guid.GetEntry() == Id(SwpNpcs::NPC_DEMONIC_VAPOR_TRAIL))
        {
            if (Creature* trail = GetLivingCreature(player, guid))
                hazards.push_back(trail);
        }
    }

    return hazards;
}

// The beam chasing the player. The beam is only a visual, so bots find its target instead, the
// invisible Demonic Vapor trigger NPC that the player summoned. It starts moving only after the
// beam shows, so bots know no more than players do.
Creature* GetFelmystOwnDemonicVapor(Player* player)
{
    for (ObjectGuid const& guid : GetDemonicVapors(player))
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_DEMONIC_VAPOR))
            continue;

        Creature* beam = GetLivingCreature(player, guid);
        if (beam && beam->GetSummonerGUID() == player->GetGUID())
            return beam;
    }

    return nullptr;
}

bool IsNearFelmystDemonicVaporHazard(Player* player)
{
    return IsNearDemonicVaporHazard(
        player->GetPositionX(), player->GetPositionY(), GetDemonicVaporHazards(player),
        DEMONIC_VAPOR_CLEARANCE);
}

// Counts each Demonic Vapor trigger NPC as it is summoned, so the chased bot knows whether its beam
// is the first or second of the phase. The first beam's target is kept too.
void RecordFelmystDemonicVaporSummon(Player* target)
{
    if (!target)
        return;

    FelmystEncounterState& state = FelmystState(target->GetInstanceId());
    ++state.demonicVaporCount;
    if (state.demonicVaporCount == 1)
        state.firstDemonicVaporTargetGuid = target->GetGUID();
}

// The tank position nearest Felmyst rather than nearest the tank, so whichever tank has aggro holds
// her at the same position instead of moving her to another.
Position const& GetFelmystActiveTankGroundPosition(Unit& felmyst)
{
    Position const* bestPosition = &FELMYST_TANK_POSITIONS[0];
    float bestDistance = std::numeric_limits<float>::max();

    for (Position const& position : FELMYST_TANK_POSITIONS)
    {
        float const distance = felmyst.GetExactDist2d(position);
        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestPosition = &position;
        }
    }

    return *bestPosition;
}

Position GetFelmystGroundStackPosition(Player* bot, Unit& felmyst, FelmystGroundStack stack)
{
    Position const center = GetGroundStackCenter(bot, felmyst, stack);
    float destinationZ = bot->GetMapWaterOrGroundLevel(
        center.GetPositionX(), center.GetPositionY(), bot->GetPositionZ());

    if (destinationZ <= INVALID_HEIGHT)
        destinationZ = bot->GetPositionZ();

    return Position(center.GetPositionX(), center.GetPositionY(), destinationZ);
}

FelmystGroundStack GetClosestFelmystGroundStack(Player* bot, Unit* felmyst, Player* reference)
{
    if (!felmyst || !reference)
        return FelmystGroundStack::None;

    FelmystGroundStack bestStack = FelmystGroundStack::None;
    float bestDistance = std::numeric_limits<float>::max();
    for (FelmystGroundStack stack : {
             FelmystGroundStack::Back, FelmystGroundStack::Left, FelmystGroundStack::Right })
    {
        float const stackDistance =
            reference->GetExactDist2d(GetGroundStackCenter(bot, *felmyst, stack));
        if (stackDistance < bestDistance)
        {
            bestDistance = stackDistance;
            bestStack = stack;
        }
    }

    return bestStack;
}

float GetFelmystFrontAngle(Player* bot, Unit& felmyst)
{
    Position const* front = &GetFelmystActiveTankGroundPosition(felmyst);
    Player* mainTank = GetGroupMainTank(bot);
    if (mainTank && mainTank->IsAlive() && felmyst.IsInMap(mainTank))
        front = mainTank;
    else if (Unit* victim = felmyst.GetVictim())
        front = victim;

    return felmyst.GetAbsoluteAngle(front);
}

bool TryGetFelmystRangedPosition(Player* bot, Unit* felmyst, Position& position)
{
    if (!felmyst || bot->GetMapId() != SWP_MAP_ID || !PlayerbotAI::IsRanged(bot))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    bool const botIsHealer = PlayerbotAI::IsHeal(bot);
    ObjectGuid const botGuid = bot->GetGUID();
    uint32 stackIndex = 0;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !bot->IsInMap(member) || !GET_PLAYERBOT_AI(member) ||
            !PlayerbotAI::IsRanged(member))
        {
            continue;
        }

        if (PlayerbotAI::IsHeal(member) == botIsHealer && member->GetGUID() < botGuid)
            ++stackIndex;
    }

    // Healers spread across all three stacks for healing coverage (the back stack can reach all
    // three with heals). Ranged DPS alternates between the sides only, leaving the back for melee.
    FelmystGroundStack const stack = botIsHealer ?
        static_cast<FelmystGroundStack>(stackIndex % 3) :
        (stackIndex % 2 == 0 ? FelmystGroundStack::Left : FelmystGroundStack::Right);

    position = GetFelmystGroundStackPosition(bot, *felmyst, stack);
    return true;
}

bool ShouldPositionInFelmystGroundStack(Player* bot, Unit* felmyst)
{
    // Felmyst casts at most one Encapsulate per ground phase. After it, bots do not return to their
    // stacks as it is no longer necessary.
    if (!felmyst || felmyst->IsFlying() || DidEncapsulateOccurThisGroundPhase(bot))
        return false;

    // Felmyst's victim needs to stay put so she does not move, and the main tank has no stack
    // position because it should either be the victim or trying to get aggro.
    if (felmyst->GetVictim() == bot ||
        (PlayerbotAI::IsTank(bot) && PlayerbotAI::IsMainTank(bot)))
    {
        return false;
    }

    // On initial landing, let a tank get aggro before assuming positions.
    if (felmyst->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT)
    {
        Unit* victim = felmyst->GetVictim();
        Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
        if (!victimPlayer || !PlayerbotAI::IsTank(victimPlayer))
            return false;
    }

    return !GetFelmystEncapsulateTarget(bot);
}

bool IsFelmystLanding(Unit* felmyst)
{
    Position destination;
    if (!TryGetFlightDestination(felmyst, destination))
        return false;

    float const rightDistance = destination.GetExactDist2d(FELMYST_RIGHT_LANDING_POSITION);
    float const leftDistance = destination.GetExactDist2d(FELMYST_LEFT_LANDING_POSITION);
    return rightDistance <= FELMYST_LOCATION_MATCH_DISTANCE ||
        leftDistance <= FELMYST_LOCATION_MATCH_DISTANCE;
}

void AdvanceFelmystEncounterState(Unit* felmyst)
{
    if (!felmyst)
        return;

    FelmystEncounterState& state = FelmystState(felmyst->GetInstanceId());
    bool const flying = felmyst->IsFlying();

    // The pull, where Felmyst is seen flying before ever being seen on the ground, isn't a takeoff.
    if (state.lastSeenFlightState == FelmystFlightState::Flying && !flying)
    {
        state.touchdownMs = getMSTime();
        ClearFelmystAirPhaseState(state);
    }
    else if (state.lastSeenFlightState == FelmystFlightState::Grounded && flying)
    {
        state.airPhaseEnd = GetNearestFelmystAirEnd(felmyst);
        state.touchdownMs = 0;
        state.takeoffMs = getMSTime();
        state.encapsulateOccurredThisGroundPhase = false;
    }

    state.lastSeenFlightState = flying ? FelmystFlightState::Flying : FelmystFlightState::Grounded;

    if (!flying)
        return;

    AdvanceFelmystFogBreathTracker(felmyst, state.fogBreath);
    AdvanceFelmystFogTracker(felmyst, state);
}

FelmystAirEnd GetNearestFelmystAirEnd(Unit* felmyst)
{
    if (!felmyst)
        return FelmystAirEnd::None;

    return felmyst->GetExactDist2d(FELMYST_WEST_GROUP_POSITIONS[0]) <
        felmyst->GetExactDist2d(FELMYST_EAST_GROUP_POSITIONS[0]) ?
        FelmystAirEnd::West : FelmystAirEnd::East;
}

Position const& GetFelmystGroupPosition(FelmystAirEnd end, uint8 demonicVaporCount)
{
    auto const& positions = end == FelmystAirEnd::West ?
        FELMYST_WEST_GROUP_POSITIONS : FELMYST_EAST_GROUP_POSITIONS;

    return positions[std::min<size_t>(demonicVaporCount, positions.size() - 1)];
}

std::vector<Position> const& GetFelmystDemonicVaporRoute(FelmystAirEnd end, uint8 demonicVaporCount)
{
    bool const second = demonicVaporCount == 2;
    if (end == FelmystAirEnd::West)
        return second ? FELMYST_WEST_SECOND_VAPOR_ROUTE : FELMYST_WEST_FIRST_VAPOR_ROUTE;

    return second ? FELMYST_EAST_SECOND_VAPOR_ROUTE : FELMYST_EAST_FIRST_VAPOR_ROUTE;
}

// Where the raid gathers: in the air phase, G0, G1, or G2 at the end chosen at takeoff; on the
// ground, for the early move, G0 at the end nearer Felmyst.
bool TryGetFelmystAirGroupPosition(Unit* felmyst, Position& position)
{
    if (!felmyst)
        return false;

    if (!felmyst->IsFlying())
    {
        position = GetFelmystGroupPosition(GetNearestFelmystAirEnd(felmyst), 0);
        return true;
    }

    FelmystEncounterState const* state = FindFelmystState(felmyst->GetInstanceId());
    if (!state || state->airPhaseEnd == FelmystAirEnd::None)
        return false;

    position = GetFelmystGroupPosition(state->airPhaseEnd, state->demonicVaporCount);
    return true;
}

// From takeoff until Felmyst first heads for a lane's start, for every bot not chased by a beam.
bool IsFelmystAirGroupMoveActive(Player* player, Unit* felmyst)
{
    if (!felmyst)
        return false;

    FelmystEncounterState const* state = FindFelmystState(felmyst->GetInstanceId());
    return state && state->airPhaseEnd != FelmystAirEnd::None && !state->laneReadThisPhase &&
        !GetFelmystOwnDemonicVapor(player);
}

bool IsFelmystEarlyMoveDue(Player* player, Unit* felmyst)
{
    if (!felmyst || felmyst->IsFlying())
        return false;

    FelmystEncounterState const* state = FindFelmystState(felmyst->GetInstanceId());
    if (!state || !state->touchdownMs)
        return false;

    Position const& groupPosition = GetFelmystGroupPosition(GetNearestFelmystAirEnd(felmyst), 0);
    float const excessDistance =
        player->GetExactDist2d(groupPosition) - FELMYST_EARLY_MOVE_FREE_DISTANCE;

    if (excessDistance <= 0.0f)
        return false;

    uint32 const leadMs =
        static_cast<uint32>(excessDistance / FELMYST_EARLY_MOVE_SPEED * IN_MILLISECONDS);

    return GetMSTimeDiffToNow(state->touchdownMs) + leadMs >= FELMYST_GROUND_PHASE_DURATION_MS;
}

// A step toward the destination, or else 30°, 60°, or 90° to either side of it. A step that would
// end near the crate is never taken; one that would end near a trail or beam, or inside
// refusedLane, is refused. CrossingOnly: no step was allowed, but the direct one is walkable and
// only refused, so a caller may take it anyway. Blocked: not even that.
FelmystAirStep TryGetFelmystAirStep(
    Player* bot, Position const& destination, std::vector<Creature*> const& hazards,
    float hazardClearance, FogLane refusedLane, float& stepX, float& stepY)
{
    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    float const stepDistance = std::min(PATH_STEP_DISTANCE, bot->GetExactDist2d(destination));
    float const directAngle = bot->GetAbsoluteAngle(&destination);

    auto const isRefused = [&](float x, float y)
    {
        if (refusedLane != FogLane::None && !IsFelmystClearOfFogLane(x, y, refusedLane))
            return true;

        return IsNearDemonicVaporHazard(x, y, hazards, hazardClearance);
    };

    auto const canStep = [&](float x, float y)
    {
        float stepZ = 0.0f;
        return CanTakeStepTowards(bot, x, y, stepDistance, stepX, stepY, stepZ) &&
            !IsNearFelmystCrate(stepX, stepY);
    };

    constexpr float headingStep = static_cast<float>(M_PI) / 6.0f;
    constexpr std::array headingOffsets = { 0, 1, -1, 2, -2, 3, -3 };
    bool directStepRefused = false;

    for (int const offset : headingOffsets)
    {
        float const angle = directAngle + offset * headingStep;
        float const x = botX + std::cos(angle) * stepDistance;
        float const y = botY + std::sin(angle) * stepDistance;

        if (IsNearFelmystCrate(x, y))
            continue;

        if (isRefused(x, y))
        {
            directStepRefused |= offset == 0;
            continue;
        }

        if (canStep(x, y) && !isRefused(stepX, stepY))
            return FelmystAirStep::Step;
    }

    if (directStepRefused &&
        canStep(botX + std::cos(directAngle) * stepDistance,
            botY + std::sin(directAngle) * stepDistance))
    {
        return FelmystAirStep::CrossingOnly;
    }

    return FelmystAirStep::Blocked;
}

// The nearest point clear of every trail, other player's beam, and the crate, in eight directions
// out to FELMYST_VAPOR_AVOIDANCE_SEARCH_RADIUS, that the bot can reach in a straight line.
bool TryGetFelmystVaporAvoidancePosition(
    Player* bot, std::vector<Creature*> const& hazards, Position& destination)
{
    constexpr uint8 directionCount = 8;
    constexpr float directionStep = 2.0f * static_cast<float>(M_PI) / directionCount;
    constexpr float ringStep = 1.0f;
    constexpr uint8 ringCount =
        static_cast<uint8>(FELMYST_VAPOR_AVOIDANCE_SEARCH_RADIUS / ringStep);

    auto const isClear = [&hazards](float x, float y)
    {
        return !IsNearFelmystCrate(x, y) &&
            !IsNearDemonicVaporHazard(x, y, hazards, DEMONIC_VAPOR_CLEARANCE);
    };

    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();

    for (uint8 ring = 1; ring <= ringCount; ++ring)
    {
        float const distance = ring * ringStep;
        for (uint8 direction = 0; direction < directionCount; ++direction)
        {
            float const angle = direction * directionStep;
            float const x = botX + std::cos(angle) * distance;
            float const y = botY + std::sin(angle) * distance;
            if (!isClear(x, y))
                continue;

            float stepX = 0.0f;
            float stepY = 0.0f;
            float stepZ = 0.0f;
            if (!CanTakeStepTowards(bot, x, y, distance, stepX, stepY, stepZ) ||
                !isClear(stepX, stepY))
            {
                continue;
            }

            destination = Position(stepX, stepY, bot->GetPositionZ());
            return true;
        }
    }

    return false;
}

bool IsFelmystClearOfFogLane(float positionX, float positionY, FogLane lane)
{
    return GetDistancePastFogThreshold(positionX, positionY, lane) >= FOG_CLEAR_PAST_THRESHOLD;
}

// The nearest point FOG_STOP_PAST_THRESHOLD past the lane's threshold line.
Position GetFelmystFogStopPosition(Player* bot, FogLane lane)
{
    float directionX = 0.0f;
    float directionY = 0.0f;
    if (!TryGetFogSafeDirection(lane, directionX, directionY))
        return bot->GetPosition();

    float const shortfall = FOG_STOP_PAST_THRESHOLD -
        GetDistancePastFogThreshold(bot->GetPositionX(), bot->GetPositionY(), lane);

    return Position(
        bot->GetPositionX() + directionX * shortfall, bot->GetPositionY() + directionY * shortfall,
        bot->GetPositionZ());
}

FogLane GetFelmystPostThirdBreathLane(Unit* felmyst)
{
    FelmystEncounterState const* state = GetFelmystAirborneState(felmyst);
    return state && IsPostThirdBreathWindowOpen(state->fogBreath) ?
        state->fogBreath.lastCompletedLane : FogLane::None;
}

// The lane of the coming or current breath, if the player is not yet clear of it; otherwise None.
FogLane GetFelmystFogLaneToClear(Player* player, Unit* felmyst)
{
    FelmystEncounterState const* state = GetFelmystAirborneState(felmyst);
    if (!state)
        return FogLane::None;

    FogOfCorruptionState const& fog = state->fogOfCorruption;
    if (fog.phase == FogPhase::None || fog.phase == FogPhase::Recovery ||
        fog.lane == FogLane::None ||
        getMSTimeDiff(fog.phaseStartMs, getMSTime()) >= fog.phaseGraceMs ||
        IsFelmystClearOfFogLane(player->GetPositionX(), player->GetPositionY(), fog.lane))
    {
        return FogLane::None;
    }

    return fog.lane;
}

bool IsFelmystFogMovementSuppressed(Unit* felmyst)
{
    FelmystEncounterState const* state = GetFelmystAirborneState(felmyst);
    if (!state)
        return false;

    return state->fogOfCorruption.phase != FogPhase::None ||
        IsPostThirdBreathWindowOpen(state->fogBreath);
}

bool IsFelmystAirPhaseTargetSuppressed(Unit* felmyst)
{
    FelmystEncounterState const* state = GetFelmystAirborneState(felmyst);
    return state && state->takeoffMs && !IsFelmystLanding(felmyst);
}

// From takeoff until she leaves for the side point.
bool IsFelmystOverTakeoffPoint(Unit* felmyst)
{
    if (!felmyst || !felmyst->IsFlying())
        return false;

    FelmystEncounterState const* state = FindFelmystState(felmyst->GetInstanceId());
    return state && state->takeoffMs &&
        GetMSTimeDiffToNow(state->takeoffMs) < FELMYST_TAKEOFF_HOVER_END_MS;
}

// In the air phase, Felmyst can't drop below 1 HP, so damage beyond that is wasted until she lands.
bool IsFelmystTakeoffFocusActive(Unit* felmyst)
{
    return felmyst && felmyst->GetHealth() > 1 && IsFelmystOverTakeoffPoint(felmyst);
}

bool IsFelmystDpsCooldownWindowOpen(Player* bot, Unit* felmyst)
{
    if (!felmyst || felmyst->IsFlying())
        return false;

    FelmystEncounterState const* state = FindFelmystState(felmyst->GetInstanceId());
    if (!state || !state->touchdownMs)
        return false;

    uint32 const sinceTouchdownMs = GetMSTimeDiffToNow(state->touchdownMs);
    if (sinceTouchdownMs < FELMYST_DPS_COOLDOWN_START_MS)
        return false;

    return !PlayerbotAI::IsMelee(bot) || sinceTouchdownMs < FELMYST_MELEE_DPS_COOLDOWN_END_MS;
}

bool TryGetFelmystLandingApproachDestination(
    Player* bot, FogLane lastCompletedLane, Unit* felmyst, Position& destination)
{
    float directionX = 0.0f;
    float directionY = 0.0f;
    if (!felmyst || !TryGetFogSafeDirection(lastCompletedLane, directionX, directionY))
        return false;

    FogSafeThreshold const& threshold = FOG_SAFE_THRESHOLDS[static_cast<uint8>(lastCompletedLane)];
    float const length = threshold.a.GetExactDist2d(threshold.b);
    float const alongX = (threshold.b.GetPositionX() - threshold.a.GetPositionX()) / length;
    float const alongY = (threshold.b.GetPositionY() - threshold.a.GetPositionY()) / length;
    Position const projection = ClosestPointOnSegment(*felmyst, threshold.a, threshold.b);
    float const projectionAlong = threshold.a.GetExactDist2d(projection);
    std::vector<Creature*> const hazards = GetDemonicVaporHazards(bot);

    constexpr float maxClearance = 30.0f;
    constexpr float clearanceStep = 3.0f;
    constexpr float maxLateralOffset = 20.0f;
    constexpr float lateralStep = 5.0f;
    constexpr uint32 clearanceStepCount =
        static_cast<uint32>((maxClearance - FOG_STOP_PAST_THRESHOLD) / clearanceStep);
    constexpr uint32 lateralStepCount =
        static_cast<uint32>(2.0f * maxLateralOffset / lateralStep);

    float bestDistance = std::numeric_limits<float>::max();
    float bestX = 0.0f;
    float bestY = 0.0f;

    for (uint32 clearanceIndex = 0; clearanceIndex <= clearanceStepCount; ++clearanceIndex)
    {
        float const clearance =
            FOG_STOP_PAST_THRESHOLD + static_cast<float>(clearanceIndex) * clearanceStep;

        for (uint32 lateralIndex = 0; lateralIndex <= lateralStepCount; ++lateralIndex)
        {
            float const lateral =
                -maxLateralOffset + static_cast<float>(lateralIndex) * lateralStep;

            float const along = projectionAlong + lateral;
            if (along < 0.0f || along > length)
                continue;

            float const x = projection.GetPositionX() + directionX * clearance + alongX * lateral;
            float const y = projection.GetPositionY() + directionY * clearance + alongY * lateral;
            float const distance = felmyst->GetExactDist2d(x, y);
            if (distance >= bestDistance ||
                IsNearDemonicVaporHazard(x, y, hazards, FOG_DESTINATION_VAPOR_CLEARANCE))
            {
                continue;
            }

            bestDistance = distance;
            bestX = x;
            bestY = y;
        }
    }

    if (bestDistance == std::numeric_limits<float>::max())
        return false;

    float z = bot->GetMapWaterOrGroundLevel(bestX, bestY, bot->GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = bot->GetPositionZ();

    destination = Position(bestX, bestY, z);
    return true;
}

bool IsFelmystLandingHoldWindowActive(Player* bot)
{
    FelmystEncounterState const* state = FindFelmystState(bot->GetInstanceId());
    return state && state->landingDpsWaitStartMs;
}

bool IsFelmystLandingDpsHoldActive(Player* bot)
{
    return IsFelmystLandingHoldWindowActive(bot) &&
        (!PlayerbotAI::IsTank(bot) || !PlayerbotAI::IsMainTank(bot));
}

// Pets are held while Felmyst flies, so they don't run through vapor trails, and through the
// landing hold window. Held pets don't fight the Unyielding Dead either.
bool IsFelmystPetHoldActive(Player* bot)
{
    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    if (!felmyst)
        return false;

    if (IsFelmystLandingHoldWindowActive(bot))
        return true;

    if (!felmyst->IsFlying())
        return false;

    // Imps and water elementals reach Felmyst without moving, so they keep attacking her over the
    // takeoff point.
    Pet* pet = bot->GetPet();
    bool const isRangedPet = pet &&
        (pet->GetEntry() == Id(SwpNpcs::NPC_IMP) ||
         pet->GetEntry() == Id(SwpNpcs::NPC_WATER_ELEMENTAL) ||
         pet->GetEntry() == Id(SwpNpcs::NPC_WATER_ELEMENTAL_PERM));

    return !isRangedPet || !IsFelmystTakeoffFocusActive(felmyst);
}

void RecordFelmystIncomingEncapsulateTarget(Player* target)
{
    if (!target)
        return;

    uint32 const now = getMSTime();
    IncomingEncapsulateState& state = FelmystState(target->GetInstanceId()).incomingEncapsulate;

    if (state.targetGuid != target->GetGUID())
        state.targetRecordedMs = now;

    state.targetGuid = target->GetGUID();
    state.refreshedMs = now;
    state.auraObserved = false;
}

Player* GetFelmystEncapsulateTarget(Player* player)
{
    Group* group = player->GetGroup();
    if (!group)
        return nullptr;

    uint32 const now = getMSTime();
    if (FelmystEncounterState* felmystState = FindFelmystState(player->GetInstanceId()))
    {
        auto& incomingState = felmystState->incomingEncapsulate;
        Player* incomingTarget = ObjectAccessor::GetPlayer(*player, incomingState.targetGuid);
        if (incomingTarget && !player->IsInSameRaidWith(incomingTarget))
            incomingTarget = nullptr;

        if (incomingTarget && incomingTarget->HasAura(Id(SwpSpells::SPELL_ENCAPSULATE)))
        {
            incomingState.auraObserved = true;
            felmystState->encapsulateOccurredThisGroundPhase = true;
            return incomingTarget;
        }

        if (!incomingTarget || incomingState.auraObserved ||
            getMSTimeDiff(incomingState.refreshedMs, now) >= INCOMING_ENCAPSULATE_EXPIRY_MS)
        {
            felmystState->incomingEncapsulate = IncomingEncapsulateState{};
        }
        else
        {
            return getMSTimeDiff(incomingState.targetRecordedMs, now) >= ENCAPSULATE_DELAY_MS ?
                incomingTarget : nullptr;
        }
    }

    Player* closestTarget = nullptr;
    float closestDistance = std::numeric_limits<float>::max();

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !player->IsInMap(member) ||
            !member->HasAura(Id(SwpSpells::SPELL_ENCAPSULATE)))
        {
            continue;
        }

        float const distance = player->GetExactDist(member);
        if (distance < closestDistance)
        {
            closestTarget = member;
            closestDistance = distance;
        }
    }

    if (closestTarget)
        FelmystState(player->GetInstanceId()).encapsulateOccurredThisGroundPhase = true;

    return closestTarget;
}

bool ShouldMoveAwayFromFelmystEncapsulateTarget(
    Player* player, Unit* felmyst, Player* encapsulateTarget)
{
    if (!felmyst || !encapsulateTarget || encapsulateTarget == player ||
        felmyst->GetVictim() == player)
    {
        return false;
    }

    return player->GetExactDist2d(encapsulateTarget) < ENCAPSULATE_CLEARANCE;
}

bool DidEncapsulateOccurThisGroundPhase(Player* bot)
{
    FelmystEncounterState const* state = FindFelmystState(bot->GetInstanceId());
    return state && state->encapsulateOccurredThisGroundPhase;
}

Player* GetFelmystGasNovaDispelTarget(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* closestTarget = nullptr;
    float closestDistance = std::numeric_limits<float>::max();

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !bot->IsInMap(member) ||
            !member->HasAura(Id(SwpSpells::SPELL_GAS_NOVA)))
        {
            continue;
        }

        float const distance = bot->GetExactDist(member);
        if (distance < closestDistance)
        {
            closestTarget = member;
            closestDistance = distance;
        }
    }

    return closestTarget;
}

// CanCastSpell() ignores mana and fails for any spell with a cast bar while the bot is moving, so
// it would stop the move toward a Mass Dispel (1.5s cast) partway.
bool IsFelmystMassDispelReady(Player* bot)
{
    uint32 const spellId = Id(SwpSpells::SPELL_MASS_DISPEL);
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
    if (!spellInfo || !bot->HasSpell(spellId) || bot->GetSpellHistory()->HasCooldown(spellId))
        return false;

    return static_cast<int32>(bot->GetPower(POWER_MANA)) >=
        spellInfo->CalcPowerCost(bot, spellInfo->GetSchoolMask());
}

Player* GetFelmystCharmedTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    bool const isMelee = PlayerbotAI::IsMelee(bot);
    bool const isRanged = PlayerbotAI::IsRanged(bot);
    float const standardSpellRange = isRanged ? GetStandardSpellRange(botAI) : 0.0f;
    Player* lowestHpTarget = nullptr;
    uint32 lowestHp = std::numeric_limits<uint32>::max();

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !bot->IsInMap(member))
            continue;

        if (!member->HasAura(Id(SwpSpells::SPELL_FOG_OF_CORRUPTION_CHARM)))
            continue;

        if (isMelee && !bot->IsWithinMeleeRange(member))
            continue;

        if (isRanged && !IsWithinStandardSpellRange(bot, member, standardSpellRange))
            continue;

        if (member->GetHealth() < lowestHp)
        {
            lowestHp = member->GetHealth();
            lowestHpTarget = member;
        }
    }

    return lowestHpTarget;
}

// Shared encounter state

FelmystEncounterState& FelmystState(uint32 instanceId)
{
    std::optional<FelmystEncounterState>& state = SwpState(instanceId).felmyst;
    if (!state)
        state.emplace();

    return *state;
}

FelmystEncounterState* FindFelmystState(uint32 instanceId)
{
    SwpInstanceState* state = FindSwpState(instanceId);
    return state && state->felmyst ? &*state->felmyst : nullptr;
}

}
