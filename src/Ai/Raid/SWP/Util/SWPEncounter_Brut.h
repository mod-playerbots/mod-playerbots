/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SWPENCOUNTERBRUT_H
#define PLAYERBOTS_SWPENCOUNTERBRUT_H

#include "ObjectGuid.h"
#include "Position.h"
#include <array>
#include <cmath>
#include <optional>
#include <unordered_map>

class Player;
class Unit;

namespace SwpHelpers
{

enum class BrutallusRangedBurnState : uint8
{
    None,
    MovingToInnerLane,
    TraversingInnerLane,
    MovingToBurnPosition,
    AtBurnPosition,
    MovingToOuterLane,
    TraversingOuterLane,
    ReturningToNormalPosition
};

struct BrutallusMeleePosition
{
    float radius;
    float angleOffset;
};

inline constexpr float DEGREE_TO_RADIAN = M_PI / 180.0f;

// Ranged slots are 4.4 yd apart, so neighbors stopped this far from each other remain outside
// Burn's 2 yd spread.
inline constexpr float BRUTALLUS_ARRIVAL_DISTANCE = 1.0f;
// How often the position actions check the group for bots that joined or left.
inline constexpr uint32 BRUTALLUS_ASSIGNMENT_REBUILD_INTERVAL_MS = 2 * IN_MILLISECONDS;

// Meteor Slash splits 20,000 fire damage between the players in its 120° cone, and each player hit
// takes 75% more fire damage per stack. With a typical raid configuration, the 4th slash hits hard
// enough to potentially one-shot ranged players.
inline constexpr uint8 BRUTALLUS_METEOR_SLASH_SWAP_STACKS = 3;
inline constexpr float BRUTALLUS_TANK_POSITION_RADIUS = 15.0f;
// The tanks stand 120° apart, Meteor Slash's cone width, so the ranged group behind the tank he
// faces is inside the cone and the other group is outside it.
inline constexpr float BRUTALLUS_ASSIST_TANK_ANGLE_OFFSET = -120.0f * DEGREE_TO_RADIAN;

inline constexpr float BRUTALLUS_ANCHOR_TOLERANCE = 4.0f;
// Bearing from Brutallus to the main tank. With the tolerance below, every final position of the
// layout is on walkable floor and off the crate, wherever on the anchor he stands.
inline constexpr float BRUTALLUS_MAIN_TANK_BEARING = -52.0f * DEGREE_TO_RADIAN;
inline constexpr float BRUTALLUS_MAIN_TANK_BEARING_TOLERANCE = 10.0f * DEGREE_TO_RADIAN;
// The main tank gives up and stops moving if it has not finished positioning Brutallus after trying
// for this long. Based on modeling, this result should be very rare.
inline constexpr uint32 BRUTALLUS_PLACEMENT_TIMEOUT_MS = 25 * IN_MILLISECONDS;

// Before backing away, the main tank moves around Brutallus onto the line from him to the anchor,
// at this radius so he doesn't follow yet. The tank is lined up once within the angle below of
// that line.
inline constexpr float BRUTALLUS_TANK_LINE_UP_RADIUS = 17.0f;
inline constexpr float BRUTALLUS_TANK_LINE_UP_ANGLE = 12.0f * DEGREE_TO_RADIAN;
// The main tank drags Brutallus by backing out this far past the distance at which he stops chasing
// (20 yd, center to center, or 20.45 yd if the tank has Bloodlust). He follows the tank up to 8 yd
// toward the anchor each time. He ignores a victim until it is more than 0.2 yd from where he last
// reacted to it, but the tank's steps are never shorter than BRUTALLUS_TANK_MIN_STEP, so he still
// follows.
inline constexpr float BRUTALLUS_DRAG_MARGIN = 0.1f;

// Brutallus backs away from a victim within 9.75 yd of his center (9.98 yd with Bloodlust).
inline constexpr float BRUTALLUS_TANK_MIN_RADIUS = 12.0f;
// The main tank steps forward only within this angle of Brutallus, and backward only within
// this angle of straight away from him, so he is never behind the tank (more than 90°).
inline constexpr float BRUTALLUS_TANK_STEER_ANGLE = 60.0f * DEGREE_TO_RADIAN;
// CanTakeStepTowards refuses moves under 0.5 yd, so a nearer destination is overrun to this.
inline constexpr float BRUTALLUS_TANK_MIN_STEP = 0.6f;
// The crate blocks movement (players have to jump over it), but the navmesh treats most of it as
// floor. So while placing Brutallus, the main tank's steps keep this far from its center.
inline constexpr float BRUTALLUS_CRATE_CLEARANCE = 3.0f;

inline constexpr float BRUTALLUS_MELEE_ARRIVAL_DISTANCE = 0.5f;
// Arcs at 4, 8, 12, and 16 yd from Brutallus, centered opposite the direction halfway between the
// tanks. They keep melee more than 90° from both tanks, so melee stay behind Brutallus whichever
// tank he faces and cannot be parried. A bot up to 0.5 yd off its position still clears that 90°
// by 3°. Each position is at least 3 yd from its neighbors, so Burn doesn't spread, and melee
// never need to leave their positions. Positions fill by angle from the center line, smallest
// first, and nearest Brutallus first at the same angle.
inline constexpr std::array BRUTALLUS_MELEE_POSITIONS = {
    BrutallusMeleePosition{ 4.0f, 0.0f },
    BrutallusMeleePosition{ 8.0f, 0.0f },
    BrutallusMeleePosition{ 16.0f, 0.0f },
    BrutallusMeleePosition{ 12.0f, 8.0f * DEGREE_TO_RADIAN },
    BrutallusMeleePosition{ 12.0f, -8.0f * DEGREE_TO_RADIAN },
    BrutallusMeleePosition{ 16.0f, 12.5f * DEGREE_TO_RADIAN },
    BrutallusMeleePosition{ 16.0f, -12.5f * DEGREE_TO_RADIAN },
    BrutallusMeleePosition{ 8.0f, 23.0f * DEGREE_TO_RADIAN },
    BrutallusMeleePosition{ 8.0f, -23.0f * DEGREE_TO_RADIAN },
    BrutallusMeleePosition{ 12.0f, 24.0f * DEGREE_TO_RADIAN },
    BrutallusMeleePosition{ 12.0f, -24.0f * DEGREE_TO_RADIAN },
    BrutallusMeleePosition{ 16.0f, 25.0f * DEGREE_TO_RADIAN },
    BrutallusMeleePosition{ 16.0f, -25.0f * DEGREE_TO_RADIAN },
};
// Melee double up if every slot is taken (unlikely since there are 13 and TBC hates melee).
inline constexpr uint8 BRUTALLUS_TOTAL_MELEE_POSITIONS = BRUTALLUS_MELEE_POSITIONS.size();

inline constexpr float BRUTALLUS_RANGED_TANK_OFFSET = 10.0f;
inline constexpr float BRUTALLUS_NORMAL_RANGED_RADIUS =
    BRUTALLUS_TANK_POSITION_RADIUS + BRUTALLUS_RANGED_TANK_OFFSET;
inline constexpr float BRUTALLUS_RANGED_GROUP_ARC_WIDTH = 90.0f * DEGREE_TO_RADIAN;
inline constexpr uint8 BRUTALLUS_RANGED_POSITIONS_PER_GROUP = 10;
// Ranged double up if every slot is taken (unlikely even though TBC hates melee, as there are 20).
inline constexpr uint8 BRUTALLUS_TOTAL_RANGED_POSITIONS = BRUTALLUS_RANGED_POSITIONS_PER_GROUP * 2;

// Burning ranged step in to the inner lane and move along it until level with their Burn pad, then
// step out to the pad. Once Burn ends, they step out to the outer lane and move along it until
// level with their own position, then step in to it. This way, a burning bot never passes within
// 2 yd of a bot without Burn.
inline constexpr float BRUTALLUS_LANE_OFFSET = 5.0f;
inline constexpr float BRUTALLUS_INNER_LANE_RADIUS =
    BRUTALLUS_NORMAL_RANGED_RADIUS - BRUTALLUS_LANE_OFFSET;
inline constexpr float BRUTALLUS_OUTER_LANE_RADIUS =
    BRUTALLUS_NORMAL_RANGED_RADIUS + BRUTALLUS_LANE_OFFSET;
inline constexpr uint8 BRUTALLUS_TOTAL_BURN_PADS = 8;
inline constexpr float BRUTALLUS_BURN_PAD_RADIUS = BRUTALLUS_NORMAL_RANGED_RADIUS;

// Where Brutallus is held: open floor 19 yd from his spawn point, with room for the ranged layout
// (Meteor Slash cones and Burn positions/run paths) on all sides.
inline Position const BRUTALLUS_ANCHOR_POSITION = { 1472.0f, 594.0f, 22.4f };

float GetBrutallusMainTankAngle(Unit& brutallus, Player* mainTank);
float GetBrutallusAssistTankAngle(Unit& brutallus, Player* assistTank, float mainTankAngle);
Position GetBrutallusPositionAtAngle(Player* bot, Unit& brutallus, float angle, float radius);
Position GetBrutallusMainTankDestination(Player* bot, Unit& brutallus);
bool GetBrutallusMainTankStep(
    Player* bot, Unit& brutallus, Position const& destination, float& stepX, float& stepY,
    float& stepZ, bool& backwards);
bool IsBrutallusMainTankInPlace(Player* bot, Unit& brutallus);
bool TryGetBrutallusAssignedPositionIndex(Player* bot, uint8& positionIndex);
Position GetBrutallusMeleePosition(
    Player* bot, Unit& brutallus, Player* mainTank, Player* assistTank, uint8 meleeIndex);
Position GetBrutallusRangedPosition(
    Player* bot, Unit& brutallus, Player* mainTank, Player* assistTank, uint8 rangedIndex,
    float radius);
bool TryGetBrutallusBurnPadPosition(
    Player* bot, Unit& brutallus, Player* mainTank, uint8 rangedIndex, float radius,
    Position& position);
Position GetBrutallusLaneStep(Player* bot, Unit& brutallus, Position const& target, float radius);
bool ReleaseBrutallusBurnPad(Player* bot);
bool IsBrutallusTank(Player* player);
bool HasBrutallusBurn(Player* player);
bool HasBrutallusBurnInDeadScar(Player* bot);

// Shared encounter state

struct BrutallusEncounterState
{
    std::unordered_map<ObjectGuid, uint8> rangedAssignments;
    std::unordered_map<ObjectGuid, uint8> meleeAssignments;
    std::unordered_map<ObjectGuid, uint8> rangedBurnPadAssignments;
    std::unordered_map<ObjectGuid, BrutallusRangedBurnState> rangedBurnStates;
    std::optional<uint32> rangedAssignmentRebuildMs;
    std::optional<uint32> meleeAssignmentRebuildMs;
};

BrutallusEncounterState& BrutallusState(uint32 instanceId);
BrutallusEncounterState* FindBrutallusState(uint32 instanceId);
BrutallusRangedBurnState GetBrutallusBurnState(
    BrutallusEncounterState const& state, ObjectGuid guid);

}

#endif
