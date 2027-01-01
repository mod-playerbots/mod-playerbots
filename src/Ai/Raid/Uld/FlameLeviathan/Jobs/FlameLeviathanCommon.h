/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANCOMMON_H
#define PLAYERBOTS_ULDFLAMELEVIATHANCOMMON_H

#include "ObjectGuid.h"
#include "Position.h"
#include "RaidFight.h"
#include "RaidRows.h"
#include "UldData.h"
#include <initializer_list>
#include <vector>

namespace UldFlameLeviathan
{
using namespace RaidRows;

enum UlduarFlameLeviathanIds
{
    NPC_FL_THORIM_HAMMER_TARGET = 33364,
    NPC_FL_MIMIRONS_INFERNO_TARGET = 33369,
    NPC_FL_MIMIRONS_INFERNO = 33370,
    NPC_FL_HODIRS_FURY_TARGET = 33108,

    SPELL_FL_PURSUED = 62374,
    SPELL_FL_FLAME_VENTS = 62396,
    NPC_FL_TURRET = 33139,
    NPC_FL_DEFENSE_TURRET = 33142,
    NPC_FL_PYRITE_CONTAINER = 33189,
    NPC_FL_MECHANOLIFT = 33214,

    NPC_FL_WRITHING_LASHER = 33387,
    NPC_FL_WARD_OF_LIFE = 34275,
    SPELL_FL_TOWER_OF_LIFE = 64482,

    SPELL_FL_RAM = 62345,
    SPELL_FL_ELECTROSHOCK = 62522,
    SPELL_FL_STEAM_RUSH = 62346,

    SPELL_FL_FIRE_CANNON = 62358,
    SPELL_FL_SHIELD_GENERATOR = 64677,

    SPELL_FL_SONIC_HORN = 62974,
    SPELL_FL_TAR = 62286,
    SPELL_FL_SPEED_BOOST = 62299,

    SPELL_FL_HODIRS_FURY_STUN = 62297,

    SPELL_FL_HURL_BOULDER = 62306,
    SPELL_FL_HURL_PYRITE_BARREL = 62490,
    SPELL_FL_DEMOLISHER_RAM = 62308,
    SPELL_FL_BLUE_PYRITE_DOT = 68605,

    SPELL_FL_MORTAR = 62634,
    SPELL_FL_ANTI_AIR_ROCKET = 64979,
    SPELL_FL_GRAB_CRATE = 62479,
    SPELL_FL_INCREASED_SPEED = 62471,
    SPELL_FL_LOAD_INTO_CATAPULT = 64414,

    SPELL_FL_THROW_PASSENGER = 62324,
    SPELL_FL_PASSENGER_LOADED = 62340,
    SPELL_FL_HOOKSHOT_AURA = 62336,

    NPC_FL_SEAT = 33114,
    SPELL_FL_SYSTEMS_SHUTDOWN = 62475,

    SPELL_FL_FIRST_AID_KIT = 64660,
};

enum class Seat : uint8
{
    None = 0,
    SiegeDriver = 1,
    SiegeGunner = 2,
    DemolisherDriver = 3,
    DemolisherGunner = 4,
    Catapult = 5,
    LeviathanSeat = 6,
    ChopperDriver = 7,
    ChopperPassenger = 8,
    OnFoot = 9,
};

inline constexpr int8 ULDUAR_FL_SEAT_RIDER = 0;
inline constexpr int8 ULDUAR_FL_SEAT_TURRET = 1;
inline constexpr int8 ULDUAR_FL_SEAT_DEVICE = 2;
inline constexpr int8 ULDUAR_FL_DEMOLISHER_GUNNER_SEAT = 1;
inline constexpr int8 ULDUAR_FL_DEMOLISHER_CATAPULT_SEAT = 3;
inline constexpr int8 ULDUAR_FL_CHOPPER_REAR_SEAT = 1;
inline constexpr uint8 ULDUAR_FL_LEVIATHAN_SEATS = 4;

enum FlameLeviathanTowerFlags
{
    FL_TOWER_STORM = 0x1,
    FL_TOWER_FLAMES = 0x2,
    FL_TOWER_FROST = 0x4,
    FL_TOWER_ALL = 0x7
};

inline constexpr float ULDUAR_FL_TOWER_HAZARD_MARGIN = 8.0f;

inline constexpr float ULDUAR_FL_ARENA_SCAN = 200.0f;

inline constexpr float ULDUAR_FL_TOWER_HAZARD_CLEAR_SCAN = 45.0f;

inline constexpr float ULDUAR_FL_FURY_RADIUS = 10.0f;
inline constexpr float ULDUAR_FL_HAMMER_RADIUS = 7.0f;
inline constexpr float ULDUAR_FL_INFERNO_RADIUS = 9.0f;

inline constexpr uint32 ULDUAR_FL_FURY_ARMED_MS = 6500;
inline constexpr uint32 ULDUAR_FL_FURY_STUN_MS = 10000;

extern std::vector<Position> const ULDUAR_FL_ARENA_CORNERS;

inline constexpr float ULDUAR_FL_SIEGE_STAND_DIST = 8.0f;

inline constexpr float ULDUAR_FL_CHOPPER_STAND_DIST = 20.0f;

inline constexpr float ULDUAR_FL_STATION_LEAD_S = 1.5f;
inline constexpr float ULDUAR_FL_STATION_LEAD_MAX = 10.0f;

inline constexpr float ULDUAR_FL_STAND_NEAR = 28.0f;
inline constexpr float ULDUAR_FL_STAND_FAR = 58.0f;
inline constexpr float ULDUAR_FL_STAND_PICK_NEAR = 34.0f;
inline constexpr float ULDUAR_FL_STAND_PICK_FAR = 50.0f;
inline constexpr float ULDUAR_FL_STAND_CROWD = 8.0f;
inline constexpr float ULDUAR_FL_STAND_SPACING = 11.0f;
inline constexpr float ULDUAR_FL_STAND_CRATE_PICK = 45.0f;
inline constexpr uint32 ULDUAR_FL_STAND_LOW_FUEL = 25;
inline constexpr float ULDUAR_FL_STAND_LEAD_S = 2.0f;
inline constexpr float ULDUAR_FL_STAND_ARRIVE = 3.0f;
inline constexpr float ULDUAR_FL_STAND_PATCH_MARGIN = 1.0f;
inline constexpr float ULDUAR_FL_STAND_PICK_SLACK = 0.5f;

inline constexpr float ULDUAR_FL_CENTRE_TURN_DEADZONE = 15.0f;
inline constexpr float ULDUAR_FL_TAR_LEAD_DIST = 30.0f;

inline constexpr float ULDUAR_FL_FACING_TOLERANCE = 0.1f;

inline constexpr float ULDUAR_FL_ARRIVE_TOLERANCE = 8.0f;

inline constexpr float ULDUAR_FL_REPOSITION_EPSILON = 6.0f;

inline constexpr uint32 ULDUAR_FL_ELECTROSHOCK_COST = 20;
inline constexpr uint32 ULDUAR_FL_RAM_COST = 40;
inline constexpr uint32 ULDUAR_FL_STEAM_RUSH_COST = 40;
inline constexpr uint32 ULDUAR_FL_SONIC_HORN_COST = 20;
inline constexpr uint32 ULDUAR_FL_FIRE_CANNON_COST = 20;
inline constexpr uint32 ULDUAR_FL_SPEED_BOOST_COST = 50;
inline constexpr uint32 ULDUAR_FL_INCREASED_SPEED_COST = 25;
inline constexpr uint32 ULDUAR_FL_PYRITE_BARREL_COST = 5;

inline constexpr uint32 ULDUAR_FL_PYRITE_MAX_STACKS = 10;
inline constexpr uint32 ULDUAR_FL_PYRITE_REFRESH_RESERVE = 20;
inline constexpr uint32 ULDUAR_FL_PYRITE_GUNNER_RESERVE = 10;

inline constexpr uint32 ULDUAR_FL_PYRITE_REFRESH_SLACK_MS = 2000;

inline constexpr uint32 ULDUAR_FL_PYRITE_FLIGHT_MS = 3000;
inline constexpr uint32 ULDUAR_FL_PYRITE_FLIGHT_TIMEOUT_MS = 5000;
inline constexpr uint32 ULDUAR_FL_PYRITE_FLIGHT_MIN_MS = 500;
inline constexpr int32 ULDUAR_FL_PYRITE_LANDING_JUMP_MS = 250;

inline constexpr float ULDUAR_FL_STEAM_RUSH_DIST = 35.0f;
inline constexpr float ULDUAR_FL_STEAM_RUSH_AIM_ARC = float(M_PI) / 4.0f;
inline constexpr uint32 ULDUAR_FL_STEAM_RUSH_COOLDOWN_MS = 15000;

inline constexpr uint32 ULDUAR_FL_STEAM_RUSH_GCD_MS = 2000;
inline constexpr uint32 ULDUAR_FL_VENT_RUSH_LEAD_MS = 5000;
inline constexpr uint32 ULDUAR_FL_VENT_INTERVAL_MS = 20000;

inline constexpr uint32 ULDUAR_FL_VENT_APPROACH_LEAD_MS = 2000;

inline constexpr float ULDUAR_FL_ELECTROSHOCK_CONE_RADIUS = 25.0f;
inline constexpr float ULDUAR_FL_RAM_CONE_RADIUS = 15.0f;
inline constexpr float ULDUAR_FL_SONIC_HORN_CONE_RADIUS = 35.0f;

inline constexpr float ULDUAR_FL_ELECTROSHOCK_CONE_HALF_ANGLE = 30.0f * float(M_PI) / 180.0f;
inline constexpr float ULDUAR_FL_RAM_CONE_HALF_ANGLE = 50.0f * float(M_PI) / 180.0f;
inline constexpr float ULDUAR_FL_SONIC_HORN_CONE_HALF_ANGLE = 25.0f * float(M_PI) / 180.0f;

inline constexpr uint32 ULDUAR_FL_ELECTROSHOCK_COOLDOWN_MS = 10000;
inline constexpr uint32 ULDUAR_FL_ELECTROSHOCK_RETRY_MS = 3000;

inline constexpr uint32 ULDUAR_FL_DEMOLISHER_RAM_COOLDOWN_MS = 4000;
inline constexpr uint32 ULDUAR_FL_MORTAR_COOLDOWN_MS = 1000;
inline constexpr uint32 ULDUAR_FL_SHIELD_GENERATOR_COOLDOWN_MS = 60000;
inline constexpr uint32 ULDUAR_FL_TAR_COOLDOWN_MS = 15000;
inline constexpr uint32 ULDUAR_FL_SPEED_RECAST_MS = 1000;
inline constexpr uint32 ULDUAR_FL_ANTI_AIR_ROCKET_COOLDOWN_MS = 250;
inline constexpr uint32 ULDUAR_FL_ANTI_AIR_ROCKET_LAND_SLACK_MS = 250;

inline constexpr float ULDUAR_FL_BATTERING_RAM_RADIUS = 25.0f;

inline constexpr float ULDUAR_FL_BATTERING_RAM_CAST_RANGE = 15.0f;

inline constexpr float ULDUAR_FL_HURL_BOULDER_MIN_RANGE = 10.0f;
inline constexpr float ULDUAR_FL_HURL_BOULDER_MAX_RANGE = 70.0f;
inline constexpr float ULDUAR_FL_MORTAR_MAX_RANGE = 50.0f;

inline constexpr float ULDUAR_FL_FIRE_CANNON_MIN_RANGE = 10.0f;
inline constexpr float ULDUAR_FL_FIRE_CANNON_MAX_RANGE = 70.0f;

inline constexpr float ULDUAR_FL_CANNON_SPLASH = 20.0f;
inline constexpr float ULDUAR_FL_MORTAR_SPLASH = 11.0f;

inline constexpr float ULDUAR_FL_CORNER_STANDOFF = 12.0f;

inline constexpr float ULDUAR_FL_CORNER_HOLD_RADIUS = 30.0f;

inline constexpr float ULDUAR_FL_STATION_SPACING = 12.0f;

inline constexpr float ULDUAR_FL_STATION_MAX_ARC = 2.0f * float(M_PI) / 3.0f;

inline constexpr uint32 ULDUAR_FL_CRATE_CREDIT = 25;
inline constexpr uint32 ULDUAR_FL_CRATE_YIELD_MS = 2000;

inline constexpr float ULDUAR_FL_CRATE_GRAB_RANGE = 49.0f;

inline constexpr float ULDUAR_FL_LIFT_DROP_RADIUS = 20.0f;

inline constexpr float ULDUAR_FL_KITE_WALL_INSET = 15.0f;
inline constexpr float ULDUAR_FL_KITE_CORNER_CHAMFER = 35.0f;
inline constexpr float ULDUAR_FL_KITE_ADVANCE_DIST = 30.0f;
inline constexpr float ULDUAR_FL_KITE_BOSS_CLEARANCE = 50.0f;

inline constexpr float ULDUAR_FL_KITE_FIRE_LOOKAHEAD = 30.0f;
inline constexpr float ULDUAR_FL_KITE_DETOUR_STEP = 25.0f;
inline constexpr float ULDUAR_FL_KITE_DETOUR_MAX_TURN = float(M_PI) / 2.0f;
inline constexpr float ULDUAR_FL_KITE_REROUTE_MIN_TURN = float(M_PI) / 2.0f;
inline constexpr float ULDUAR_FL_KITE_REROUTE_LOOKAHEAD = 2.0f * ULDUAR_FL_KITE_FIRE_LOOKAHEAD;

inline constexpr uint32 ULDUAR_FL_TURN_MS = 1300;
inline constexpr uint32 ULDUAR_FL_TURN_AIM_MS = 650;
inline constexpr uint32 ULDUAR_FL_TURN_AGAIN_MS = 8000;

inline constexpr int32 ULDUAR_FL_DETOUR_SIDE_STEPS = 2;
inline constexpr uint32 ULDUAR_FL_DETOUR_SIDE_HOLD_MS = 3000;
inline constexpr float ULDUAR_FL_DETOUR_GOAL_SHIFT = 15.0f;

inline constexpr float ULDUAR_FL_THROW_MAX_RANGE = 70.0f;
inline constexpr float ULDUAR_FL_THROW_APPROACH = 55.0f;
inline constexpr float ULDUAR_FL_THROW_LEAD_S = 1.0f;
inline constexpr float ULDUAR_FL_THROW_FACING_ARC = float(M_PI) / 6.0f;
inline constexpr uint32 ULDUAR_FL_CATAPULT_WAIT_MS = 10000;
inline constexpr uint32 ULDUAR_FL_CATAPULT_TURN_WAIT_MS = 6000;
inline constexpr uint32 ULDUAR_FL_CATAPULT_FUEL_SLACK = 10;
inline constexpr uint32 ULDUAR_FL_CATAPULT_FUEL_WAIT_MS = 10000;
inline constexpr uint32 ULDUAR_FL_SEAT_CLAIM_MS = 15000;
inline constexpr uint32 ULDUAR_FL_SEAT_CLAIM_GRACE_MS = 2000;
inline constexpr uint32 ULDUAR_FL_RIDER_CAP_25 = 2;
inline constexpr uint32 ULDUAR_FL_RIDER_CAP_10 = 1;
inline constexpr float ULDUAR_FL_GRAB_CRATE_SPEED = 40.0f;
inline constexpr uint32 ULDUAR_FL_GRAB_LAND_SLACK_MS = 1000;
inline constexpr uint32 ULDUAR_FL_GRAB_HOLD_MAX_MS = 5000;
inline constexpr float ULDUAR_FL_CATAPULT_STACK_YD = 4.5f;

inline constexpr int32 ULDUAR_FL_SEATS_25 = 25;
inline constexpr int32 ULDUAR_FL_SPARE_GUNNERS_25 = 2;
inline constexpr uint32 ULDUAR_FL_PLAYER_REGUN_MS = 5000;

inline constexpr float ULDUAR_FL_PICKUP_ARRIVE = 3.0f;
inline constexpr uint32 ULDUAR_FL_PICKUP_TIMEOUT_MS = 20000;
inline constexpr float ULDUAR_FL_REGUN_RADIUS = 15.0f;
inline constexpr float ULDUAR_FL_FERRY_HOP_DIST = 10.0f;
inline constexpr float ULDUAR_FL_FERRY_ARRIVE = 4.0f;
inline constexpr float ULDUAR_FL_ON_FOOT_ARENA_MARGIN = 20.0f;

inline constexpr uint32 ULDUAR_FL_FIRST_AID_KIT_COOLDOWN_MS = 60000;
inline constexpr uint32 ULDUAR_FL_FIRST_AID_KIT_RETRY_MS = 2000;
inline constexpr float ULDUAR_FL_FIRST_AID_KIT_HEALTH_PCT = 80.0f;

inline constexpr uint32 ULDUAR_FL_FIRE_CANNON_POOL = 100;

bool Has(std::vector<ObjectGuid> const& guids, ObjectGuid guid);
GuidVector GuidsFrom(Player* bot, char const* value);
GuidVector const& NearestNpcs(Player* bot);
GuidVector const& PossibleTargets(Player* bot);
GuidVector const& HazardsInSight(Player* bot);
GuidVector const& AddsInSight(Player* bot);
void ForgetView(Player* bot);
bool SeesOnlyArena(Player* bot);
std::vector<Creature*> InSightRange(Player* bot, std::vector<uint32> const& entries);
std::vector<Creature*> ArenaCreatures(Player* bot, std::vector<uint32> const& entries);
std::vector<Unit*> Listed(Player* bot, GuidVector const& guids, std::initializer_list<uint32> entries);

Position SpotAt(Position const& from, float bearing, float yards);
Position Toward(Position const& from, Position const& to, float yards);
float TurnBetween(float bearing, float reference);
Position ArenaCentre();
Position CornerPostPoint(uint8 corner);
bool InArena(Position const& pos, float margin = 0.0f);

Unit* Boss(Player* bot);
bool Engaged(Player* bot);
bool IsShutdown(Unit* boss);
bool IsVentChanneling(Unit* boss);

Unit* PassengerOf(Unit* hull, int8 seat);
Player* PlayerIn(Unit* hull, int8 seat);
Unit* GunOf(Unit* demolisher);
Unit* GunHolder(Unit* demolisher);
Player* CatapultPassenger(Unit* demolisher);
Player* ChopperPassenger(Unit* chopper);
bool IsGunnerless(Unit* demolisher);

Seat SeatOf(Player* member);
Unit* HullOf(Player* member);
bool IsDriver(Player* member);
Unit* DrivenHull(Player* member, uint32 entry);
bool IsPursued(Player* member);
bool IsCrewUsable(Player* member);
bool CanRide(Player* member);
bool RidesAsSpare(Player* bot);
bool LeaveVehicle(Player* bot);

bool InConeRange(Unit* caster, Unit* target, float radius);
bool InCone(Unit* vehicle, Unit* target, float halfAngle, float radius);
bool FaceForCone(Unit* vehicle, Unit* target, float halfAngle, float radius);
bool OnGlobalCooldown(Unit* vehicle, uint32 spellId);
void StartCooldown(Unit* vehicle, uint32 spellId, uint32 cooldownMs);
bool Shoot(Player* bot, uint32 spellId, Unit* target, uint32 cooldownMs = 1000);
bool CastOnSelf(Player* bot, uint32 spellId, uint32 cost, uint32 cooldownMs);
}

#endif
