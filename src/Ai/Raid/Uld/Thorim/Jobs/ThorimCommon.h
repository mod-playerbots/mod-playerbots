/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMCOMMON_H
#define PLAYERBOTS_ULDTHORIMCOMMON_H

#include "ObjectGuid.h"
#include "Position.h"
#include "RaidDefensive.h"
#include "UldData.h"

#include <array>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class Player;
class PlayerbotAI;
class Unit;
class WorldObject;

namespace UldThorim
{
enum UlduarThorimIds
{
    NPC_DARK_RUNE_ACOLYTE_I = 32886,
    NPC_CAPTURED_MERCENARY_SOLDIER_ALLY = 32885,
    NPC_CAPTURED_MERCENARY_SOLDIER_HORDE = 32883,
    NPC_CAPTURED_MERCENARY_CAPTAIN_ALLY = 32908,
    NPC_CAPTURED_MERCENARY_CAPTAIN_HORDE = 32907,
    NPC_JORMUNGAR_BEHEMOT = 32882,
    NPC_DARK_RUNE_WARBRINGER = 32877,
    NPC_DARK_RUNE_EVOKER = 32878,
    NPC_DARK_RUNE_CHAMPION = 32876,
    NPC_DARK_RUNE_COMMONER = 32904,
    NPC_IRON_RING_GUARD = 32874,
    NPC_RUNIC_COLOSSUS = 32872,
    NPC_ANCIENT_RUNE_GIANT = 32873,
    NPC_DARK_RUNE_ACOLYTE_G = 33110,
    NPC_IRON_HONOR_GUARD = 32875,
    NPC_THORIM_THUNDER_ORB = 33378,
    SPELL_UNBALANCING_STRIKE = 62130,
    SPELL_THORIM_LIGHTNING_CHARGE_BUFF = 62279,

    SPELL_THORIM_RUNIC_SMASH_LEFT = 62057,
    SPELL_THORIM_RUNIC_SMASH_RIGHT = 62058,
    SPELL_THORIM_RUNIC_BARRIER = 62338,
    SPELL_THORIM_LIGHTNING_ORB_VISUAL = 62186,
    SPELL_THORIM_CHARGE_ORB = 62016,
    SPELL_THORIM_CHAIN_LIGHTNING_10 = 62131,
    SPELL_THORIM_CHAIN_LIGHTNING_25 = 64390,
    SPELL_THORIM_LEVER_OPENING = 68398,

    NPC_SIF = 33196,
    NPC_SIF_BLIZZARD = 32879,
    SPELL_SIF_BLIZZARD_ZONE_10 = 62576,
    SPELL_SIF_BLIZZARD_ZONE_25 = 62602,
    SPELL_SIF_FROSTBOLT_VOLLEY_10 = 62580,
    SPELL_SIF_FROSTBOLT_VOLLEY_25 = 62604,
    SPELL_SIF_FROSTBOLT_10 = 62583,
    SPELL_SIF_FROSTBOLT_25 = 62601,
};

inline constexpr float ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD = 429.6094f;
inline constexpr float ULDUAR_THORIM_AXIS_Z_PATHING_ISSUE_DETECT = 410.0f;

inline constexpr float ULDUAR_THORIM_SIF_BLIZZARD_RADIUS = 15.0f;

inline constexpr float ULDUAR_THORIM_BLIZZARD_ZONE_REACH = 9.8f;
inline constexpr float ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE = 11.0f;
inline constexpr float ULDUAR_THORIM_RING_BLIZZARD_STEP_RADIUS = 15.0f;
inline constexpr float ULDUAR_THORIM_RING_BLIZZARD_LAST_STEP_RADIUS = 20.0f;
inline constexpr float ULDUAR_THORIM_RING_BLIZZARD_LEAD = 8.0f;

inline constexpr float ULDUAR_THORIM_BLIZZARD_SCAN_RANGE = 70.0f;

inline constexpr float ULDUAR_THORIM_CAMP_BLIZZARD_ESCAPE_RADIUS = 15.0f;
inline constexpr float ULDUAR_THORIM_CAMP_MAX_BOSS_RANGE = 32.0f;

inline constexpr float ULDUAR_THORIM_FROST_NOVA_STEP_RADIUS = 16.0f;
inline constexpr float ULDUAR_THORIM_FROST_NOVA_STEP_SEARCH = 20.0f;
inline constexpr float ULDUAR_THORIM_FROST_NOVA_STEP_BOSS_CLEARANCE = 18.0f;
inline constexpr float ULDUAR_THORIM_FROST_NOVA_STEP_ARRIVE = 0.5f;
inline constexpr uint32 ULDUAR_THORIM_FROST_NOVA_ROOT_MS = 5000;
inline constexpr uint32 ULDUAR_THORIM_FROST_NOVA_WINDOW_MS = 6000;
inline constexpr uint32 ULDUAR_THORIM_SIF_SCAN_INTERVAL_MS = 250;
inline constexpr float ULDUAR_THORIM_SIF_LANDING_MOVE = 1.0f;

inline constexpr float ULDUAR_THORIM_BLIZZARD_SPEED_FACTOR = 0.35f;
inline constexpr float ULDUAR_THORIM_CAMP_CONE_STEP_RADIUS = 20.0f;
inline constexpr float ULDUAR_THORIM_CAMP_CONE_EXIT_RADIUS = 32.0f;
inline constexpr float ULDUAR_THORIM_CONE_STEP_MARGIN = 0.1309f;
inline constexpr float ULDUAR_THORIM_CAMP_CONE_STEP_MIN_BOSS_RANGE = 12.0f;

inline constexpr float ULDUAR_THORIM_SWEEP_STEP = 2.0f;
inline constexpr float ULDUAR_THORIM_SWEEP_ANGLE_STEP = static_cast<float>(M_PI) / 8.0f;

inline constexpr float ULDUAR_THORIM_FLOOR_RANGE = 110.0f;

inline constexpr float ULDUAR_THORIM_GATE_RADIUS = 10.0f;
inline constexpr float ULDUAR_THORIM_GATE_FOLLOW_DISTANCE = 5.0f;

inline constexpr float ULDUAR_THORIM_GAUNTLET_TETHER_DISTANCE = 20.0f;
inline constexpr float ULDUAR_THORIM_GAUNTLET_HEALER_STANDOFF = 15.0f;
static_assert(ULDUAR_THORIM_GAUNTLET_HEALER_STANDOFF < ULDUAR_THORIM_GAUNTLET_TETHER_DISTANCE);

inline constexpr float ULDUAR_THORIM_ENCOUNTER_PROXIMITY = 200.0f;
inline constexpr float ULDUAR_THORIM_WING_MAX_Z = 425.0f;

inline constexpr float ULDUAR_THORIM_BALCONY_BOX_MIN_X = 2100.0f;
inline constexpr float ULDUAR_THORIM_BALCONY_BOX_MAX_X = 2205.0f;
inline constexpr float ULDUAR_THORIM_BALCONY_BOX_MIN_Y = -455.0f;
inline constexpr float ULDUAR_THORIM_BALCONY_BOX_MAX_Y = -280.0f;
inline constexpr float ULDUAR_THORIM_BALCONY_BOX_MAX_Z = 450.0f;

inline constexpr float ULDUAR_THORIM_RAMP_BOX_MIN_X = 2150.0f;
inline constexpr float ULDUAR_THORIM_RAMP_BOX_MAX_X = 2235.0f;
inline constexpr float ULDUAR_THORIM_RAMP_BOX_MIN_Y = -445.0f;
inline constexpr float ULDUAR_THORIM_RAMP_BOX_MAX_Y = -385.0f;

inline constexpr float ULDUAR_THORIM_COLOSSUS_SEARCH_RANGE = 150.0f;

inline constexpr uint32 ULDUAR_THORIM_RUNIC_SMASH_LATCH_MS = 10000;
inline constexpr uint32 ULDUAR_THORIM_RUNIC_SMASH_BREAK_GAP_MS = 3000;
inline constexpr float ULDUAR_THORIM_RUNIC_SMASH_LEFT_HAND_MAX_X = 2222.06f;
inline constexpr float ULDUAR_THORIM_RUNIC_SMASH_RIGHT_HAND_MIN_X = 2234.95f;
inline constexpr float ULDUAR_THORIM_RUNIC_SMASH_RADIUS = 10.0f;
inline constexpr float ULDUAR_THORIM_RUNIC_SMASH_MARGIN = 1.0f;
inline constexpr float ULDUAR_THORIM_RUNIC_SMASH_TANK_DEPTH = 4.0f;
inline constexpr float ULDUAR_THORIM_RUNIC_SMASH_TANK_SLACK = 2.0f;

inline constexpr uint32 ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS = 500;

inline constexpr float ULDUAR_THORIM_BARRIER_BAIL_HEALTH_PCT = 55.0f;
inline constexpr float ULDUAR_THORIM_BARRIER_RESUME_HEALTH_PCT = 80.0f;
inline constexpr float ULDUAR_THORIM_BARRIER_BAIL_DISTANCE = 14.0f;

inline constexpr float ULDUAR_THORIM_MELEE_RING_RADIUS = 8.8f;
inline constexpr uint8 ULDUAR_THORIM_MELEE_SLOTS = 3;
inline constexpr float ULDUAR_THORIM_RING_SIDE_SLOT_BEARING = 1.8326f;

inline constexpr float ULDUAR_THORIM_RING_SLOT_SEPARATION = 1.0472f;
inline constexpr float ULDUAR_THORIM_RING_ANCHOR_GAIN = 0.5f;

inline constexpr float ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP = 5.0f;
inline constexpr uint32 ULDUAR_THORIM_CHAIN_WAIT_CAP_MS = 1000;
inline constexpr uint32 ULDUAR_THORIM_CHAIN_WAIT_LEAD_MS = 5000;
inline constexpr uint32 ULDUAR_THORIM_CHAIN_LIGHTNING_PERIOD_MS = 15000;
inline constexpr uint32 ULDUAR_THORIM_CHAIN_WAIT_SLACK_MS = 500;
inline constexpr uint32 ULDUAR_THORIM_CHAIN_WAIT_MAX_MS = 3000;
inline constexpr uint32 ULDUAR_THORIM_NOVA_CHAIN_HOLD_MS = 3000;
inline constexpr float ULDUAR_THORIM_RING_CHAIN_MARGIN = 0.5f;
inline constexpr float ULDUAR_THORIM_RING_CHAIN_MIN_STEP = 1.0f;

inline constexpr float ULDUAR_THORIM_PET_SLOT_TOLERANCE = 0.3927f;

inline constexpr uint8 ULDUAR_THORIM_RANGED_SLOTS = 6;

inline constexpr uint8 ULDUAR_THORIM_OPENING_SLOTS = 4;
inline constexpr uint32 ULDUAR_THORIM_OPENING_HOLD_MIN_MS = 12500;
inline constexpr uint32 ULDUAR_THORIM_OPENING_HOLD_MAX_MS = 25000;
inline constexpr float ULDUAR_THORIM_OPENING_SETTLED_RADIUS = 8.0f;

inline constexpr float ULDUAR_THORIM_PHASE2_SPOT_TOLERANCE = 1.0f;
inline constexpr float ULDUAR_THORIM_PHASE2_HOLDER_TOLERANCE = 1.0f;
inline constexpr float ULDUAR_THORIM_SWAP_TANK_SPOT_RADIUS = 8.0f;
inline constexpr uint32 ULDUAR_THORIM_WALK_STALL_MS = 500;

inline constexpr float ULDUAR_THORIM_RING_ARRIVE_TOLERANCE = 3.0f;
inline constexpr float ULDUAR_THORIM_RING_REPOSITION_TOLERANCE = 5.0f;

inline constexpr float ULDUAR_THORIM_UNREACH_STEP_MARGIN = 4.0f;
inline constexpr float ULDUAR_THORIM_UNREACH_ARRIVED = 2.0f;
inline constexpr float ULDUAR_THORIM_UNREACH_ARENA_RADIUS = 30.0f;
inline constexpr uint32 ULDUAR_THORIM_UNREACH_GRACE_MS = 1000;

inline constexpr float ULDUAR_THORIM_DPS_TARGET_RANGE = 50.0f;

inline constexpr float ULDUAR_THORIM_TARGET_SWITCH_MARGIN = 8.0f;

inline constexpr float ULDUAR_THORIM_MELEE_TARGET_REACH = 15.0f;

inline constexpr float ULDUAR_THORIM_LIGHTNING_CHARGE_CONE_ANGLE = 1.3090f;
inline constexpr float ULDUAR_THORIM_LIGHTNING_CHARGE_MARGIN = 0.2618f;
inline constexpr float ULDUAR_THORIM_RING_CONE_CLEARANCE = 0.0873f;
inline constexpr float ULDUAR_THORIM_RING_CONE_WALK_SAMPLE = 1.0f;
inline constexpr float ULDUAR_THORIM_LIGHTNING_CHARGE_RANGE = 150.0f;

inline constexpr float ULDUAR_THORIM_LIGHTNING_CHARGE_RANGED_MARGIN = 0.0436f;

inline constexpr uint32 ULDUAR_THORIM_LIGHTNING_CHARGE_WARNING_MS = 4800;
inline constexpr uint32 ULDUAR_THORIM_CAMP_CAST_BREAK_MIN_MS = 500;

inline constexpr uint32 ULDUAR_THORIM_KILLING_SPREE_OPEN_MS = 5500;
inline constexpr uint32 ULDUAR_THORIM_KILLING_SPREE_CLOSE_MS = 9000;

inline constexpr uint32 ULDUAR_THORIM_LIGHTNING_CHARGE_DAMAGE = 27000;

inline constexpr RaidDefensiveScope ULDUAR_THORIM_DEFENSIVE_SCOPE = {ULDUAR_MAP_ID};

inline constexpr float ULDUAR_THORIM_THUNDER_ORB_MATCH_RADIUS = 4.0f;

inline constexpr float ULDUAR_THORIM_ARENA_BOX_MIN_X = 2085.0f;
inline constexpr float ULDUAR_THORIM_ARENA_BOX_MAX_X = 2185.0f;
inline constexpr float ULDUAR_THORIM_ARENA_BOX_MIN_Y = -305.0f;
inline constexpr float ULDUAR_THORIM_ARENA_BOX_MAX_Y = -214.0f;
inline constexpr float ULDUAR_THORIM_ARENA_BOX_MAX_Z = 425.0f;

inline constexpr float ULDUAR_THORIM_ARENA_FLOOR_RADIUS = 43.0f;
inline constexpr float ULDUAR_THORIM_ARENA_FLOOR_LIFT = 3.0f;
inline constexpr float ULDUAR_THORIM_ARENA_RIM_MIN_RADIUS = 36.0f;

inline constexpr float ULDUAR_THORIM_ARENA_LEASH_RADIUS = 30.0f;

inline constexpr float ULDUAR_THORIM_PET_OWNER_LEASH_RADIUS = ULDUAR_THORIM_DPS_TARGET_RANGE;

inline constexpr uint32 ULDUAR_THORIM_ARENA_MIN_MEMBERS = 3;

inline constexpr float ULDUAR_THORIM_ARENA_RING_INNER = 13.0f;
inline constexpr float ULDUAR_THORIM_ARENA_RING_OUTER = 18.0f;
inline constexpr uint8 ULDUAR_THORIM_ARENA_RING_INNER_SLOTS = 5;

inline constexpr float ULDUAR_THORIM_CHARGED_ORB_RADIUS = 32.3f;
inline constexpr float ULDUAR_THORIM_CHARGED_ORB_MARGIN = 4.0f;

inline constexpr float ULDUAR_THORIM_ARENA_MELEE_LEASH = 24.0f;

extern const Position ULDUAR_THORIM_NEAR_ARENA_CENTER;
extern const Position ULDUAR_THORIM_NEAR_ENTRANCE_POSITION;
extern const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_6_YARDS_1;
extern const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_6_YARDS_2;
extern const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_5_YARDS_1;
extern const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_10_YARDS_1;
extern const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_10_YARDS_2;
extern const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_10_YARDS_3;
extern const Position ULDUAR_THORIM_GAUNTLET_LEFT_SIDE_2_YARDS_1;
extern const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_6_YARDS_1;
extern const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_6_YARDS_2;
extern const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_5_YARDS_1;
extern const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_10_YARDS_1;
extern const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_10_YARDS_2;
extern const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_10_YARDS_3;
extern const Position ULDUAR_THORIM_GAUNTLET_RIGHT_SIDE_2_YARDS_1;
extern const Position ULDUAR_THORIM_BALCONY_1;
extern const Position ULDUAR_THORIM_BALCONY_2;
extern const Position ULDUAR_THORIM_BALCONY_3;
extern const Position ULDUAR_THORIM_BALCONY_4;
extern const Position ULDUAR_THORIM_BALCONY_5;
extern const Position ULDUAR_THORIM_JUMP_START_POINT;
extern const Position ULDUAR_THORIM_JUMP_END_POINT;
extern const Position ULDUAR_THORIM_BALCONY_HOLD1_SPOT;
extern const Position ULDUAR_THORIM_BALCONY_HOLD2_SPOT;
extern const Position ULDUAR_THORIM_BALCONY_HOLD3_SPOT;
extern const Position ULDUAR_THORIM_BALCONY_HOLD4_SPOT;
extern const Position ULDUAR_THORIM_BALCONY_HOLD5_SPOT;
extern const Position ULDUAR_THORIM_BALCONY_HOLD6_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_TANK_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_RANGE1_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_RANGE2_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_RANGE3_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_RANGE4_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_RANGE5_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_RANGE6_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_OPENING1_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_OPENING2_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_OPENING3_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_OPENING4_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_MELEE1_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_MELEE2_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_MELEE3_SPOT;
extern const Position ULDUAR_THORIM_PHASE2_OFFTANK_SPOT;
extern const Position ULDUAR_THORIM_RUNE_GIANT_HOLD_SPOT;

enum class ThorimSquad : uint8
{
    None,
    Arena,
    Gauntlet
};

enum class ThorimPhase2Role : uint8
{
    None,
    MainTank,
    OffTank,
    Ranged,
    MeleeRing
};

bool NearThorimEncounter(Player const* bot);
Unit* GetThorim(PlayerbotAI* botAI);
Unit* GetThorimRunicColossus(PlayerbotAI* botAI);
Unit* GetThorimAncientRuneGiant(PlayerbotAI* botAI);
bool ThorimInArenaBox(WorldObject const* who);
bool OnThorimArenaRim(WorldObject const* who);
bool ThorimArenaFloorPoint(Player const* bot, float x, float y, Position& out);
bool ThorimInRampBox(float x, float y);
bool ThorimSplitActive(PlayerbotAI* botAI);
bool ThorimPhase2Active(PlayerbotAI* botAI);
bool PastThorimPortcullis(Player const* who);
bool HumanInGauntlet(Player const* member);
bool MemberCounts(Player const* member, uint32 instanceId);
bool HoldsFormationSlot(Player const* member, uint32 instanceId);
bool TakesRangedSpot(Player* member);
bool IsBotPlayer(Player const* member);
bool IsThorimGauntletMob(Unit const* unit);
bool IsThorimStartPackMob(Unit const* unit);
bool ThorimSightFrom(Player const* bot, Unit const* target, float x, float y, float z);
float AbsAngleDelta(float first, float second);
float BearingFromBoss(Unit* boss, float x, float y);
bool InLightningChargeCone(float bearing, float coneBearing);
bool InLightningChargeConeRanged(float bearing, float coneBearing);

struct ThorimEncounterState;
void RefreshThorimBoss(ThorimEncounterState& state, PlayerbotAI* botAI);
void RefreshThorimColossus(ThorimEncounterState& state, PlayerbotAI* botAI);
void RefreshThorimRuneGiant(ThorimEncounterState& state, Player* bot);
}

#endif
