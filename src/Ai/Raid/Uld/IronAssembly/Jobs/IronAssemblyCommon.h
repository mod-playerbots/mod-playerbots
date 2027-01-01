/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYCOMMON_H
#define PLAYERBOTS_ULDIRONASSEMBLYCOMMON_H

#include "IronAssembly.h"
#include "Position.h"
#include "RaidFight.h"
#include "RaidRows.h"
#include "UldData.h"
#include "UldScripts.h"
#include <ctime>
#include <optional>
#include <vector>

namespace UldIronAssembly
{
using namespace RaidRows;

enum UlduarIronAssemblyIds
{
    SPELL_LIGHTNING_TENDRILS_10_MAN = 61887,
    SPELL_LIGHTNING_TENDRILS_25_MAN = 63486,
    SPELL_OVERLOAD_10_MAN = 61869,
    SPELL_OVERLOAD_25_MAN = 63481,
    SPELL_CHAIN_LIGHTNING_10_MAN = 61879,
    SPELL_CHAIN_LIGHTNING_25_MAN = 63479,
    SPELL_LIGHTNING_WHIRL_10_MAN = 61915,
    SPELL_LIGHTNING_WHIRL_25_MAN = 63483,
    SPELL_RUNE_OF_DEATH_10_MAN = 62269,
    SPELL_RUNE_OF_DEATH_25_MAN = 63490,
    SPELL_SHIELD_OF_RUNES_10_MAN = 62274,
    SPELL_SHIELD_OF_RUNES_25_MAN = 63489,
    SPELL_FUSION_PUNCH_10_MAN = 61903,
    SPELL_FUSION_PUNCH_25_MAN = 63493,
    SPELL_OVERWHELMING_POWER_10_MAN = 64637,
    SPELL_OVERWHELMING_POWER_25_MAN = 61888,
    NPC_IRON_ASSEMBLY_RUNE_OF_POWER = 33705,
    SPELL_RUNE_OF_POWER_PULSE = 61974,
};

inline constexpr float ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE = 25.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_TENDRILS_CLEARANCE = 28.0f;

inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_DANGER_RADIUS = 16.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE = 21.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SEARCH_RADIUS = 40.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SWEEP_RADIUS = 60.0f;

inline constexpr float ULDUAR_IRON_ASSEMBLY_ESCAPE_SWEEP_STEP = 2.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_ESCAPE_SWEEP_ANGLE_STEP = static_cast<float>(M_PI) / 8.0f;

inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS = 18.5f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_DETOUR_STEP = 0.7854f;

inline constexpr uint8 ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_HEADINGS = 8;
inline constexpr float ULDUAR_IRON_ASSEMBLY_STACK_SHIFT_RADIUS = 25.0f;

inline constexpr uint32 ULDUAR_IRON_ASSEMBLY_MELTDOWN_SWAP_LEAD_MS = 10000;
inline constexpr uint32 ULDUAR_IRON_ASSEMBLY_MELTDOWN_WALK_SLACK_MS = 1000;
inline constexpr float ULDUAR_IRON_ASSEMBLY_MELTDOWN_POINT_BEARING = 5.4978f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_MELTDOWN_POINT_RADIUS = 30.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_MELTDOWN_POINT_TOLERANCE = 2.0f;

inline constexpr uint32 ULDUAR_IRON_ASSEMBLY_MELTDOWN_STEP_OUT_MS = 3000;
inline constexpr float ULDUAR_IRON_ASSEMBLY_MELTDOWN_DANGER_RADIUS = 16.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_MELTDOWN_CLEARANCE = 17.0f;

inline constexpr uint32 ULDUAR_IRON_ASSEMBLY_FUSION_PUNCH_DECIDE_MS = 1500;

inline constexpr float ULDUAR_IRON_ASSEMBLY_TANK_DEFENSIVE_LAST_RESORT_PCT = 25.0f;

inline constexpr float ULDUAR_IRON_ASSEMBLY_REBIRTH_CAST_REACH = 28.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_REBIRTH_WALK_REACH = 26.0f;

inline constexpr uint32 ULDUAR_IRON_ASSEMBLY_REBUFF_WINDOW_MS = 30000;
inline constexpr float ULDUAR_IRON_ASSEMBLY_REBUFF_REACH = 30.0f;

inline constexpr float ULDUAR_IRON_ASSEMBLY_NITRO_MIN_WALK = 10.0f;

inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_RADIUS = 5.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_LIFETIME_S = 37.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_WALK_PAYBACK = 3.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_HEALER_REACH = 36.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_CAST_REACH = 28.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MIN_FROM_DEATH = 17.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_SOAK_MAX_TRAVEL = 25.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_SEARCH_RADIUS = 50.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_OWNER_RADIUS = 15.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_BOSS_OFFSET = 5.5f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_BOSS_OVERSHOOT = 2.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_PULL_START = 10.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_PULL_DONE = 3.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_PULL_TOLERANCE = 1.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_SHIFT_BRUNDIR_MIN_STACK = 27.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_SHIFT_MELEE_MIN_STACK = 11.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_SHIFT_MAX_STACK = 36.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MELEE_DEPTH = 3.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MELEE_DEPTH_MAX = 4.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MELEE_HOLD = 4.5f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_SLOT_TOLERANCE = 2.0f;

inline constexpr float ULDUAR_IRON_ASSEMBLY_LAST_RUNE_MOLGEIM_PCT = 10.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_LAST_RUNE_MIN_LEFT_S = 10.0f;
inline constexpr uint32 ULDUAR_IRON_ASSEMBLY_LAST_RUNE_MOLGEIM_PCT_MS = 700;
inline constexpr float ULDUAR_IRON_ASSEMBLY_LAST_RUNE_MAX_FROM_ANCHOR = 26.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_LAST_RUNE_BOSS_OFFSET = 11.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_LAST_RUNE_ARRIVED = 12.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_LAST_RUNE_TANK_GAP = 9.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_LAST_RUNE_TANK_TOLERANCE = 2.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_LAST_RUNE_HEADING_STEP = static_cast<float>(M_PI) / 8.0f;
inline constexpr uint8 ULDUAR_IRON_ASSEMBLY_LAST_RUNE_MIN_RING = 48;
inline constexpr uint32 ULDUAR_IRON_ASSEMBLY_LAST_RUNE_HEALER_STEP_MS = 3000;
inline constexpr float ULDUAR_IRON_ASSEMBLY_HUNTER_MIN_RANGE = 5.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_HUNTER_RANGE_MARGIN = 0.5f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_HUNTER_RUNE_DEPTH = 4.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_HUNTER_RUNE_DEPTH_MAX = 4.5f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_HUNTER_RUNE_TOLERANCE = 0.5f;

inline constexpr uint32 ULDUAR_IRON_ASSEMBLY_OPENER_BURST_WINDOW_MS = 20000;
inline constexpr int32 ULDUAR_IRON_ASSEMBLY_OPENER_BURST_MAX_COOLDOWN_MS = 180000;

inline constexpr float ULDUAR_IRON_ASSEMBLY_BRUNDIR_BEARING = 0.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_BRUNDIR_RADIUS = 28.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_STEELBREAKER_BEARING = 2.3562f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_MOLGEIM_BEARING = 3.9270f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_MELEE_BOSS_RADIUS = 16.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_STACK_BEARING = 3.1416f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_STACK_RADIUS = 10.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_BRUNDIR_LAST_STACK_RADIUS = 3.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_SLOT_TOLERANCE = 3.0f;

inline constexpr uint32 ULDUAR_IRON_ASSEMBLY_OPENING_MS = 15000;
inline constexpr float ULDUAR_IRON_ASSEMBLY_STAND_TOLERANCE = 1.5f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_STAND_REACH_SLACK = 2.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_STAND_BOSS_GAP = 10.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_STAND_SEARCH_RADIUS = 50.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_STAND_MAX_FROM_ANCHOR = 40.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_HEALER_REACH = 30.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_MOLGEIM_CASTER_REACH = 30.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_MOLGEIM_CASTER_PICK = 24.0f;

inline constexpr float ULDUAR_IRON_ASSEMBLY_ARENA_RADIUS = 78.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_ARENA_HEIGHT = 10.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_TANK_SPOT_TOLERANCE = 4.0f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_HOLD_THREAT_LEAD = 1.3f;
inline constexpr float ULDUAR_IRON_ASSEMBLY_AREA_THREAT_REACH = 20.0f;

inline constexpr uint8 ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS = 16;

inline constexpr float ULDUAR_IRON_ASSEMBLY_EMPOWERED_SPREAD_RING_RADIUS = 22.0f;

inline constexpr uint8 ULDUAR_IRON_ASSEMBLY_SPREAD_RING_SAMPLES = 64;

inline constexpr float ULDUAR_IRON_ASSEMBLY_FLOOR_TOLERANCE = 2.0f;

inline constexpr uint8 ULDUAR_IRON_ASSEMBLY_NATURE_HUNTER_SLOT = 0;
inline constexpr uint8 ULDUAR_IRON_ASSEMBLY_NATURE_TOTEM_SLOT = ULDUAR_IRON_ASSEMBLY_SPREAD_SLOTS / 2;
inline constexpr float ULDUAR_IRON_ASSEMBLY_NATURE_TOTEM_REDROP = 10.0f;

extern const Position ULDUAR_IRON_ASSEMBLY_ANCHOR;

struct MemberDesign
{
    uint32 entry;
    float bearing;
    float radius;
};

struct PowerRune
{
    Position centre;
    time_t laidAt = 0;
};

struct SoakRune
{
    Position centre;
    Position stand;
    float tolerance = ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_SLOT_TOLERANCE;
    float leftS = 0.0f;
    bool refused = true;
};

struct StackSpot
{
    Position at;
    int8 heading = -1;
};

struct CouncilSpot
{
    Position at;
    float tolerance = 0.0f;
    bool onRune = false;
};

struct RezPlan
{
    Player* druid = nullptr;
    Player* tank = nullptr;
    bool needed = true;
};

enum class MeltdownRole : uint8
{
    None,
    Hold,
    NoPartner,
    Taunt,
    Run,
    Parked,
    Late,
};

struct CouncilView
{
    IronAssemblyTargets members;
    bool active = false;
    bool empowered = false;
    bool brundirLast = false;
    bool overload = false;
    bool tendrils = false;
    bool tank = false;
    bool ranged = false;
    bool melee = false;
    bool heal = false;
    std::optional<std::vector<Player*>> here;
    std::optional<std::vector<Player*>> raid;
    std::optional<std::vector<Player*>> tanks;
    std::optional<std::vector<Position>> runesOfDeath;
    std::optional<std::vector<PowerRune>> runesOfPower;
    std::optional<Unit*> focus;
    std::optional<Unit*> assignedBoss;
    std::optional<bool> areaThreatHeld;
    std::optional<MeltdownRole> meltdownRole;
    std::optional<Player*> blowingCarrier;
    std::optional<SoakRune> soakRune;
    std::optional<StackSpot> stack;
    std::optional<std::optional<CouncilSpot>> raidSpot;
    std::optional<std::optional<CouncilSpot>> tankSpot;
    std::optional<RezPlan> rez;
};

CouncilView& ViewOf(Player* bot);
void ForgetView(Player* bot);
IronAssemblyScan& MemoryOf(Player* bot);

std::vector<Player*> const& Here(Player* bot);
std::vector<Player*> const& Raid(Player* bot);
bool InHall(Player* player);
bool HasEither(Unit const* unit, uint32 first, uint32 second);
uint32 PowerLeftMs(Unit const* unit);
MemberDesign const* DesignOf(Unit const* boss);

float Bearing(Position const& from, Position const& to);
float BearingOr(float fallback, Position const& from, Position const& to);
Position Ahead(Position const& from, float bearing, float yards);
Position Toward(Position const& from, Position const& to, float yards);
Position HallSpot(float bearing, float radius);
Position StackPoint(Player* bot);
bool OnFloor(Player* bot, Position const& spot);

std::vector<Position> FindRunesOfDeath(Player* from);
std::vector<Position> const& RunesOfDeath(Player* bot);
std::vector<PowerRune> const& RunesOfPower(Player* bot);
float RuneLeftS(time_t laidAt);
bool ClearOf(Position const& spot, std::vector<Position> const& runes, float radius);

std::optional<Position> RouteStep(Player* bot, Position const& goal);
bool MoveExactly(RaidWalkAction& walker, Player* bot, Position const& spot,
                 MovementPriority priority = MovementPriority::MOVEMENT_COMBAT);
bool WalkRoute(RaidWalkAction& walker, Player* bot, Position const& goal,
               MovementPriority priority = MovementPriority::MOVEMENT_COMBAT);

char const* Castable(Player* bot, std::initializer_list<char const*> spells, Unit* target);
}

#endif
