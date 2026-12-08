/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SWPENCOUNTERFELMYST_H
#define PLAYERBOTS_SWPENCOUNTERFELMYST_H

#include "ObjectGuid.h"
#include "Position.h"
#include "SWPShared.h"
#include <array>
#include <limits>
#include <optional>
#include <vector>

class Creature;
class Player;
class Unit;

namespace SwpHelpers
{

enum class FogLane : uint8
{
    None = std::numeric_limits<uint8>::max(),
    Top = 0,
    Middle = 1,
    Bottom = 2,
};

enum class FogPhase : uint8
{
    None,
    Windup,
    Breath,
    Recovery,
};

enum class FogLocation : uint8
{
    None,
    LeftSide,
    RightSide,
    LeftTop,
    LeftMiddle,
    LeftBottom,
    RightTop,
    RightMiddle,
    RightBottom,
};

enum class FelmystGroundStack : uint8
{
    None = std::numeric_limits<uint8>::max(),
    Back = 0,
    Left = 1,
    Right = 2,
};

enum class FelmystFlightState : uint8
{
    Unknown,
    Flying,
    Grounded,
};

// The end of the Dead Scar whose group positions and beam routes the raid uses in an air phase,
// chosen at takeoff as the one whose G0 is nearer Felmyst.
enum class FelmystAirEnd : uint8
{
    None,
    West,
    East,
};

enum class FelmystAirStep : uint8
{
    Step,
    CrossingOnly,
    Blocked,
};

struct IncomingEncapsulateState
{
    ObjectGuid targetGuid = ObjectGuid::Empty;
    uint32 targetRecordedMs = 0;
    uint32 refreshedMs = 0;
    bool auraObserved = false;
};

struct FogOfCorruptionState
{
    FogLane lane = FogLane::None;
    FogPhase phase = FogPhase::None;
    uint32 phaseStartMs = 0;
    uint32 phaseGraceMs = 0;
};

struct FogBreathState
{
    FogLocation lastDestinationLocation = FogLocation::None;
    FogLane lastCompletedLane = FogLane::None;
    FogLane armedBreathLane = FogLane::None;
    uint8 completedBreathCount = 0;
    uint32 thirdBreathCompletedMs = 0;
};

struct FogSafeThreshold
{
    Position a, b;
    bool safeSideIsNorth;  // true = safe side has higher X (north), false = lower X (south)
};

inline constexpr uint32 FELMYST_GROUND_PHASE_DURATION_MS = 60 * IN_MILLISECONDS;
// Start of air phase: 1s takeoff, then 27s over the takeoff point before flying to a side point.
inline constexpr uint32 FELMYST_TAKEOFF_HOVER_END_MS = 28 * IN_MILLISECONDS;
inline constexpr uint8 FOG_BREATHS_PER_AIR_PHASE = 3;
inline constexpr uint32 FOG_THIRD_BREATH_WINDOW_MS = 10 * IN_MILLISECONDS;
// Bots keep moving out of the coming fog lane for up to this long after the lane was last read from
// Felmyst's position or flight destination, once neither shows it any more.
inline constexpr uint32 FOG_WINDUP_GRACE_MS = 7 * IN_MILLISECONDS;
// After Felmyst's breath ends, movement other than fog avoidance stays blocked for this long.
inline constexpr uint32 FOG_RECOVERY_GRACE_MS = 2500;
// How close Felmyst or her flight destination must be to a script point to count as at it.
inline constexpr float FELMYST_LOCATION_MATCH_DISTANCE = 2.0f;

// The landing DPS hold ends this long after touchdown, at the pull and after each air phase.
inline constexpr uint32 FELMYST_GROUNDED_DPS_WAIT_MS = 3 * IN_MILLISECONDS;
// DPS cooldowns wait this long after touchdown to be used (proxy for Felmyst being in position).
inline constexpr uint32 FELMYST_DPS_COOLDOWN_START_MS = 15 * IN_MILLISECONDS;
// Melee stop starting cooldowns at this point since they can no longer attack after takeoff.
inline constexpr uint32 FELMYST_MELEE_DPS_COOLDOWN_END_MS = 50 * IN_MILLISECONDS;

inline constexpr float FELMYST_BACK_STACK_DISTANCE = 12.5f;
inline constexpr float FELMYST_SIDE_STACK_DISTANCE = 24.0f;
// Melee in the back stack stand only 0.33 yd inside her melee range (0.78 yd with Bloodlust).
inline constexpr float FELMYST_MELEE_STACK_ARRIVAL_DISTANCE = 0.25f;

// Players see Felmyst turn to her Encapsulate target just before the cast. Bots wait this long
// after the cast begins, or they would move before she has visibly turned.
inline constexpr uint32 ENCAPSULATE_DELAY_MS = 300;
// A target recorded when Encapsulate's cast begins is dropped if its aura hasn't appeared by then.
inline constexpr uint32 INCOMING_ENCAPSULATE_EXPIRY_MS = 3 * IN_MILLISECONDS;
// Encapsulate (45662) hits friendly units within this distance of its target, center to center.
inline constexpr float ENCAPSULATE_RADIUS = 20.0f;
inline constexpr float ENCAPSULATE_CLEARANCE = ENCAPSULATE_RADIUS + 2.0f;

// Mass Dispel's base range (SpellRange.dbc) is 30 yd. Cast at a point, it adds the caster's 1.5 yd
// (1.95 yd with Bloodlust) combat reach.
inline constexpr float MASS_DISPEL_REACH = 31.5f;

// The beam routes are fixed, so they only work from G0, wherever Felmyst was tanked. A bot farther
// than this from G0 leaves before takeoff by the time the extra distance takes at
// FELMYST_EARLY_MOVE_SPEED, so it reaches G0 before the first beam.
inline constexpr float FELMYST_EARLY_MOVE_FREE_DISTANCE = 35.0f;
inline constexpr float FELMYST_EARLY_MOVE_SPEED = 7.0f;

// The group stands within this distance of its air position. A loose arrival distance keeps bots
// from stacking on one point (looks more natural) and from stepping back and forth to reach it.
inline constexpr float FELMYST_GROUP_ARRIVAL_DISTANCE = 5.0f;
// The navmesh treats most of the crate as floor, so stepped moves keep this far from its center.
inline constexpr float FELMYST_CRATE_CLEARANCE = 4.0f;

inline constexpr uint32 DEMONIC_VAPOR_CACHE_INTERVAL_MS = 200;
// Measured from DEAD_SCAR_CENTER, 2D. Vapors appear within 5 yd of their target, and the targets
// stand at the group positions or run the routes, which reach 57 yd from it.
inline constexpr float DEMONIC_VAPOR_SEARCH_RADIUS = 65.0f;
// Beams and trails hit players and pets within this distance, center to center.
inline constexpr float DEMONIC_VAPOR_HAZARD_RADIUS = 3.0f;
// How far bots keep from a trail or another player's beam, except during the fog move.
inline constexpr float DEMONIC_VAPOR_CLEARANCE = DEMONIC_VAPOR_HAZARD_RADIUS + 2.0f;
inline constexpr float FOG_MOVE_VAPOR_CLEARANCE = DEMONIC_VAPOR_HAZARD_RADIUS + 1.0f;
inline constexpr float FELMYST_VAPOR_AVOIDANCE_SEARCH_RADIUS = 15.0f;
// A vapor target turns to the next point of its route within this distance of the current one.
inline constexpr float FELMYST_ROUTE_POINT_ARRIVAL_DISTANCE = 2.0f;

// The fog lane is read once Felmyst is this far from the side point she is leaving.
inline constexpr float FELMYST_LANE_READ_DISTANCE = 5.0f;
// The fog move stops this far past a lane's threshold line.
inline constexpr float FOG_STOP_PAST_THRESHOLD = 3.0f;
// A bot is considered already clear of a lane if it is this far past the threshold line.
inline constexpr float FOG_CLEAR_PAST_THRESHOLD = 2.5f;
// How far the destination after the third breath must be from any vapor.
inline constexpr float FOG_DESTINATION_VAPOR_CLEARANCE = DEMONIC_VAPOR_HAZARD_RADIUS + 5.0f;
// Frost Nova and the Frost Trap aura reach 10 yd plus the target's combat reach (3 yd for
// skeletons), so a skeleton centered within 10 yd is in reach of both.
inline constexpr float FELMYST_UNYIELDING_DEAD_CC_RADIUS = 10.0f;

// Her landing points in the boss script. Her flight destination is matched against them.
inline Position const FELMYST_LEFT_LANDING_POSITION =  { 1476.770f, 665.094f, 20.642f };
inline Position const FELMYST_RIGHT_LANDING_POSITION = { 1469.930f, 557.009f, 22.632f };

inline std::array const FELMYST_TANK_POSITIONS = {
    Position{ 1460.145f, 598.290f, 21.869f },
    Position{ 1480.587f, 636.805f, 21.713f },
    Position{ 1479.524f, 584.069f, 23.231f },
};

// The raid's positions in the air phase at each end: G0 at takeoff, G1 once the first beam is
// summoned, and G2 once the second is, each 15 yd nearer the middle of the courtyard.
inline std::array const FELMYST_WEST_GROUP_POSITIONS = {
    Position{ 1480.0f, 649.0f, 21.4f },
    Position{ 1480.0f, 634.0f, 22.3f },
    Position{ 1480.0f, 619.0f, 23.5f },
};
inline std::array const FELMYST_EAST_GROUP_POSITIONS = {
    Position{ 1473.0f, 582.0f, 22.6f },
    Position{ 1473.0f, 597.0f, 23.1f },
    Position{ 1473.0f, 612.0f, 23.3f },
};

// The routes beam targets follow, one pair for each end. Each loops out toward that end of the
// courtyard, the first north of the group and the second south, then comes back toward the middle.
// The last point is far enough away that the beam always ends first.
inline std::vector<Position> const FELMYST_WEST_FIRST_VAPOR_ROUTE = {
    Position{ 1484.9f, 653.9f, 21.6f },
    Position{ 1488.5f, 657.5f, 21.7f },
    Position{ 1494.5f, 660.8f, 22.5f },
    Position{ 1501.4f, 660.2f, 24.9f },
    Position{ 1506.8f, 655.9f, 25.9f },
    Position{ 1509.0f, 649.3f, 26.3f },
    Position{ 1507.2f, 642.7f, 26.2f },
    Position{ 1502.0f, 638.1f, 25.3f },
    Position{ 1483.4f, 621.5f, 23.8f },
};
inline std::vector<Position> const FELMYST_WEST_SECOND_VAPOR_ROUTE = {
    Position{ 1475.1f, 638.9f, 21.7f },
    Position{ 1471.5f, 642.5f, 21.4f },
    Position{ 1465.7f, 645.8f, 20.4f },
    Position{ 1459.0f, 645.8f, 19.8f },
    Position{ 1453.1f, 642.5f, 18.9f },
    Position{ 1449.8f, 636.7f, 18.4f },
    Position{ 1449.8f, 629.9f, 18.9f },
    Position{ 1453.1f, 624.1f, 19.7f },
    Position{ 1465.6f, 602.4f, 23.0f },
};
inline std::vector<Position> const FELMYST_EAST_FIRST_VAPOR_ROUTE = {
    Position{ 1477.9f, 577.1f, 23.3f },
    Position{ 1481.5f, 573.5f, 23.6f },
    Position{ 1487.5f, 570.2f, 23.7f },
    Position{ 1494.4f, 570.8f, 24.1f },
    Position{ 1499.8f, 575.1f, 25.1f },
    Position{ 1502.0f, 581.7f, 25.7f },
    Position{ 1500.2f, 588.3f, 25.6f },
    Position{ 1495.0f, 592.9f, 24.9f },
    Position{ 1476.4f, 609.5f, 23.9f },
};
inline std::vector<Position> const FELMYST_EAST_SECOND_VAPOR_ROUTE = {
    Position{ 1468.1f, 592.1f, 22.4f },
    Position{ 1464.5f, 588.5f, 21.8f },
    Position{ 1458.5f, 585.2f, 21.5f },
    Position{ 1451.6f, 585.8f, 21.1f },
    Position{ 1446.2f, 590.1f, 20.5f },
    Position{ 1444.0f, 596.7f, 19.8f },
    Position{ 1445.8f, 603.3f, 19.9f },
    Position{ 1451.0f, 607.9f, 20.3f },
    Position{ 1469.6f, 624.5f, 22.0f },
};

// Felmyst's side points, one at each end of the courtyard, where she hovers between breaths. From
// one she flies to a lane's start at that end; after the breath, to the other end's side point.
inline Position const FOG_LEFT_SIDE =  { 1469.064f, 729.585f, 59.824f, 4.677f };
inline Position const FOG_RIGHT_SIDE = { 1458.556f, 502.200f, 59.900f, 1.606f };

// Where each lane's breath begins at each end, above and beyond the playable courtyard. Felmyst
// hovers there for 5s, then breathes fog along the lane on her way to its point at the other end.
inline std::array const FOG_LEFT_LANES = {
    Position{ 1494.745f, 704.000f, 50.085f, 4.747f },
    Position{ 1469.923f, 703.239f, 50.086f, 4.747f },
    Position{ 1446.515f, 701.518f, 50.085f, 4.747f },
};
inline std::array const FOG_RIGHT_LANES = {
    Position{ 1492.820f, 515.668f, 50.083f, 1.449f },
    Position{ 1466.732f, 515.595f, 50.572f, 1.449f },
    Position{ 1441.640f, 520.520f, 50.083f, 1.449f },
};

// One line per lane, about 5 yd outside the fog's edge on the side the bots escape to.
// In WoW, X points north and Y west.
inline std::array const FOG_SAFE_THRESHOLDS = {
    FogSafeThreshold{ // Top lane safe threshold
        Position{ 1470.122f, 660.345f, 20.462f }, // west end
        Position{ 1470.358f, 560.042f, 22.635f }, // east end
        false, // safe side used is south
    },
    FogSafeThreshold{ // Middle lane safe threshold
        Position{ 1498.880f, 675.159f, 22.511f }, // west end
        Position{ 1497.864f, 546.197f, 26.351f }, // east end
        true, // safe side used is north
    },
    FogSafeThreshold{ // Bottom lane safe threshold
        Position{ 1477.381f, 659.824f, 21.051f }, // west end
        Position{ 1477.397f, 555.516f, 23.968f }, // east end
        true, // safe side used is north
    }
};

GuidVector FindFelmystDemonicVaporGuids(Player* player);
std::vector<Creature*> GetDemonicVaporHazards(Player* player);
Creature* GetFelmystOwnDemonicVapor(Player* player);
bool IsNearFelmystDemonicVaporHazard(Player* player);
void RecordFelmystDemonicVaporSummon(Player* target);
Position const& GetFelmystActiveTankGroundPosition(Unit& felmyst);
Position GetFelmystGroundStackPosition(Player* bot, Unit& felmyst, FelmystGroundStack stack);
FelmystGroundStack GetClosestFelmystGroundStack(Player* bot, Unit* felmyst, Player* reference);
float GetFelmystFrontAngle(Player* bot, Unit& felmyst);
bool TryGetFelmystRangedPosition(Player* bot, Unit* felmyst, Position& position);
bool ShouldPositionInFelmystGroundStack(Player* bot, Unit* felmyst);
bool IsFelmystLanding(Unit* felmyst);
void AdvanceFelmystEncounterState(Unit* felmyst);
FelmystAirEnd GetNearestFelmystAirEnd(Unit* felmyst);
Position const& GetFelmystGroupPosition(FelmystAirEnd end, uint8 demonicVaporCount);
std::vector<Position> const& GetFelmystDemonicVaporRoute(
    FelmystAirEnd end, uint8 demonicVaporCount);
bool TryGetFelmystAirGroupPosition(Unit* felmyst, Position& position);
bool IsFelmystAirGroupMoveActive(Player* player, Unit* felmyst);
bool IsFelmystEarlyMoveDue(Player* player, Unit* felmyst);
FelmystAirStep TryGetFelmystAirStep(
    Player* bot, Position const& destination, std::vector<Creature*> const& hazards,
    float hazardClearance, FogLane refusedLane, float& stepX, float& stepY);
bool TryGetFelmystVaporAvoidancePosition(
    Player* bot, std::vector<Creature*> const& hazards, Position& destination);
bool IsFelmystClearOfFogLane(float positionX, float positionY, FogLane lane);
Position GetFelmystFogStopPosition(Player* bot, FogLane lane);
FogLane GetFelmystPostThirdBreathLane(Unit* felmyst);
FogLane GetFelmystFogLaneToClear(Player* player, Unit* felmyst);
bool IsFelmystFogMovementSuppressed(Unit* felmyst);
bool IsFelmystAirPhaseTargetSuppressed(Unit* felmyst);
bool IsFelmystOverTakeoffPoint(Unit* felmyst);
bool IsFelmystTakeoffFocusActive(Unit* felmyst);
bool IsFelmystDpsCooldownWindowOpen(Player* bot, Unit* felmyst);
bool TryGetFelmystLandingApproachDestination(
    Player* bot, FogLane lastCompletedLane, Unit* felmyst, Position& destination);
bool IsFelmystLandingHoldWindowActive(Player* bot);
bool IsFelmystLandingDpsHoldActive(Player* bot);
bool IsFelmystPetHoldActive(Player* bot);
void RecordFelmystIncomingEncapsulateTarget(Player* target);
Player* GetFelmystEncapsulateTarget(Player* player);
bool ShouldMoveAwayFromFelmystEncapsulateTarget(
    Player* player, Unit* felmyst, Player* encapsulateTarget);
bool DidEncapsulateOccurThisGroundPhase(Player* bot);
Player* GetFelmystGasNovaDispelTarget(Player* bot);
bool IsFelmystMassDispelReady(Player* bot);
Player* GetFelmystCharmedTarget(PlayerbotAI* botAI);

// Shared encounter state

struct FelmystEncounterState
{
    IncomingEncapsulateState incomingEncapsulate;
    bool encapsulateOccurredThisGroundPhase = false;
    FelmystFlightState lastSeenFlightState = FelmystFlightState::Unknown;
    std::optional<uint32> touchdownMs;
    std::optional<uint32> takeoffMs;
    FelmystAirEnd airPhaseEnd = FelmystAirEnd::None;
    uint8 demonicVaporCount = 0;
    ObjectGuid firstDemonicVaporTargetGuid = ObjectGuid::Empty;
    bool laneReadThisPhase = false;
    FogOfCorruptionState fogOfCorruption;
    FogBreathState fogBreath;
    std::optional<uint32> landingDpsWaitStartMs;
    std::optional<uint32> landingTouchdownMs;
};

FelmystEncounterState& FelmystState(uint32 instanceId);
FelmystEncounterState* FindFelmystState(uint32 instanceId);

}

#endif
