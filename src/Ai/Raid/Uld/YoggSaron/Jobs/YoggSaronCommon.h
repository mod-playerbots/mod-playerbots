/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONCOMMON_H
#define PLAYERBOTS_YOGGSARONCOMMON_H

#include "ObjectGuid.h"
#include "Position.h"
#include "RaidFight.h"
#include "RaidRows.h"
#include "UldData.h"
#include "YoggSaronRayLeg.h"
#include <iterator>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class Creature;
class GameObject;
class LastMovement;
class Player;
class PlayerbotAI;
class SpellInfo;
class Unit;
class WorldObject;

namespace UldYoggSaron
{
using namespace RaidRows;

enum UlduarYoggSaronIds
{
    ACTION_ILLUSION_DRAGONS = 1,
    ACTION_ILLUSION_ICECROWN = 2,
    ACTION_ILLUSION_STORMWIND = 3,
    NPC_GUARDIAN_OF_YS = 33136,
    NPC_YOGG_SARON = 33288,
    NPC_OMINOUS_CLOUD = 33292,
    NPC_RUBY_CONSORT = 33716,
    NPC_AZURE_CONSORT = 33717,
    NPC_BRONZE_CONSORT = 33718,
    NPC_EMERALD_CONSORT = 33719,
    NPC_OBSIDIAN_CONSORT = 33720,
    NPC_ALEXTRASZA = 33536,
    NPC_MALYGOS_ILLUSION = 33535,
    NPC_NELTHARION = 33523,
    NPC_YSERA = 33495,
    GO_DRAGON_SOUL = 194462,
    NPC_SARA_PHASE_1 = 33134,
    NPC_LICH_KING_ILLUSION = 33441,
    NPC_IMMOLATED_CHAMPION = 33442,
    NPC_SUIT_OF_ARMOR = 33433,
    NPC_GARONA = 33436,
    NPC_KING_LLANE = 33437,
    NPC_DEATHSWORN_ZEALOT = 33567,
    NPC_INFLUENCE_TENTACLE = 33943,
    NPC_DEATH_RAY = 33881,
    NPC_DEATH_ORB = 33882,
    NPC_BRAIN = 33890,
    NPC_CRUSHER_TENTACLE = 33966,
    NPC_CONSTRICTOR_TENTACLE = 33983,
    NPC_CORRUPTOR_TENTACLE = 33985,
    NPC_IMMORTAL_GUARDIAN = 33988,
    NPC_LAUGHING_SKULL = 33990,
    NPC_ARMY_OF_THE_DEAD_GHOUL = 24207,
    NPC_SANITY_WELL = 33991,
    NPC_DESCEND_INTO_MADNESS = 34072,
    NPC_MARKED_IMMORTAL_GUARDIAN = 36064,
    SPELL_SANITY = 63050,
    SPELL_SARAS_BLESSING = 63134,
    SPELL_SARAS_FERVOR = 63138,
    SPELL_SHAMANISTIC_RAGE = 30823,
    SPELL_BRAIN_LINK = 63802,
    SPELL_BRAIN_LINK_DAMAGE = 63803,
    SPELL_BRAIN_LINK_OK = 63804,
    SPELL_MALADY_OF_THE_MIND = 63830,
    SPELL_MALADY_OF_THE_MIND_JUMP = 63881,
    SPELL_SHADOW_BARRIER = 63894,
    SPELL_TELEPORT_TO_CHAMBER = 63997,
    SPELL_TELEPORT_TO_ICECROWN = 63998,
    SPELL_TELEPORT_TO_STORMWIND = 63989,
    SPELL_ILLUSION_ROOM = 63988,
    SPELL_TELEPORT_BACK = 63992,
    SPELL_CANCEL_ILLUSION_AURA = 63993,
    SPELL_INDUCE_MADNESS = 64059,
    SPELL_LUNATIC_GAZE_YS = 64163,
    SPELL_DARK_VOLLEY = 63038,
    SPELL_DARK_VOLLEY_H = 65330,
    SPELL_SQUEEZE = 64125,
    SPELL_WEAKENED = 64162,
    SPELL_EMPOWERED = 65294,
    SPELL_DIMINISH_POWER = 64145,
    SPELL_LUNATIC_GAZE_SKULL = 64168,
    SPELL_SHADOW_NOVA_SARA = 65719,
    SPELL_SHATTERED_ILLUSION = 64173,
    SPELL_SHADOW_BEACON = 64465,
    SPELL_EMPOWERING_SHADOWS_10 = 64468,
    SPELL_EMPOWERING_SHADOWS_25 = 64486,
    SPELL_GUARDIAN_DRAIN_LIFE = 64159,
    SPELL_GUARDIAN_DRAIN_LIFE_H = 64160,
    SPELL_AURA_MASTERY = 31821,
    SPELL_CONCENTRATION_AURA = 19746,
    SPELL_DEAFENING_ROAR = 64189,
    SPELL_DISTRACTING_SHOT = 20736,
    SPELL_DETERRENCE = 19263,
    SPELL_WARRIOR_TAUNT = 355,
    SPELL_WARRIOR_VIGILANCE = 50720,
    SPELL_PALADIN_HAND_OF_RECKONING = 62124,
    SPELL_PALADIN_RIGHTEOUS_DEFENSE = 31789,
    SPELL_DEATH_KNIGHT_DARK_COMMAND = 56222,
    SPELL_DRUID_GROWL = 6795,
    SPELL_DRUID_BEAR_FORM = 5487,
    SPELL_DRUID_DIRE_BEAR_FORM = 9634,
    SPELL_HEROISM_SHAMAN = 32182,
    SPELL_BLOODLUST_SHAMAN = 2825,
    SPELL_SATED = 57724,
    SPELL_EXHAUSTION = 57723,
    SPELL_CLOAK_OF_SHADOWS = 31224,
    SPELL_ARMY_OF_THE_DEAD = 42650,
    ITEM_VALANYR = 46017,
    GO_FLEE_TO_THE_SURFACE_PORTAL = 194625,
    GO_CHAMBER_ILLUSION_DOORS = 194635,
    GO_ICECROWN_ILLUSION_DOORS = 194636,
    GO_STORMWIND_ILLUSION_DOORS = 194637,
};

inline constexpr float ULDUAR_YOGG_SARON_BOSS_ROOM_AXIS_Z_PATHING_ISSUE_DETECT = 300.0f;
inline constexpr float ULDUAR_YOGG_SARON_BRAIN_ROOM_AXIS_Z_PATHING_ISSUE_DETECT = 200.0f;
inline constexpr float ULDUAR_YOGG_SARON_SEARCH_RANGE = 200.0f;
inline constexpr float ULDUAR_YOGG_SARON_STORMWIND_KEEPER_RADIUS = 60.0f;
inline constexpr float ULDUAR_YOGG_SARON_ICECROWN_CITADEL_RADIUS = 60.0f;
inline constexpr float ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_RADIUS = 60.0f;
inline constexpr float ULDUAR_YOGG_SARON_BRAIN_ROOM_RADIUS = 50.0f;

inline constexpr float ULDUAR_YOGG_SARON_PLATFORM_MAX_Z = 340.0f;
inline constexpr float ULDUAR_YOGG_SARON_BRAIN_LEVEL_MIN_Z = 230.0f;
inline constexpr float ULDUAR_YOGG_SARON_BRAIN_LEVEL_MAX_Z = 250.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_BRAIN_TEAM_MIN_SANITY = 60;
inline constexpr uint32 ULDUAR_YOGG_SARON_LAST_TRIP_MIN_SANITY = 50;
inline constexpr float ULDUAR_YOGG_SARON_LAST_TRIP_BRAIN_PCT = 60.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_SANITY_LOW = 40;

inline constexpr float ULDUAR_YOGG_SARON_NITRO_MIN_WALK = 40.0f;

inline constexpr float ULDUAR_YOGG_SARON_BRAIN_CHARGE_MIN_GAIN = 8.0f;

inline constexpr float ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS = 9.5f;

inline constexpr uint32 ULDUAR_YOGG_SARON_CLOUD_LEAD_MS = 6000;

inline constexpr uint32 ULDUAR_YOGG_SARON_WALK_CLOUD_STEPS = 8;

inline constexpr float ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS = 17.0f;
inline constexpr float ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS = 20.0f;

inline constexpr float ULDUAR_YOGG_SARON_FERVOR_HOLD_RADIUS = 22.0f;

inline constexpr float ULDUAR_YOGG_SARON_GUARDIAN_NOVA_HEALTH_PCT = 20.0f;

inline constexpr float ULDUAR_YOGG_SARON_FERVOR_NOVA_HEALTH_PCT = 50.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_NOVA_EXPECTED_DAMAGE = 28600;
inline constexpr uint32 ULDUAR_YOGG_SARON_NOVA_RESISTED_DAMAGE = 25740;
inline constexpr uint32 ULDUAR_YOGG_SARON_NOVA_RESISTED_AT = 130;

inline constexpr float ULDUAR_YOGG_SARON_NOVA_SOON_HEALTH_PCT = 20.0f;
inline constexpr float ULDUAR_YOGG_SARON_NOVA_NOW_HEALTH_PCT = 10.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_NOVA_SOON_WINDOW_MS = 12000;
inline constexpr uint32 ULDUAR_YOGG_SARON_NOVA_NOW_DUE_MS = 4000;
inline constexpr uint32 ULDUAR_YOGG_SARON_NOVA_OVERDUE_NEED_MS = 1;
inline constexpr int32 ULDUAR_YOGG_SARON_NOVA_RAGE_LEAVE_MS = 3000;

inline constexpr uint32 ULDUAR_YOGG_SARON_NOVA_MAX_CHAIN = 2;

inline constexpr uint8 ULDUAR_YOGG_SARON_NOVA_FEINT_CUT_PCT = 50;

inline constexpr uint32 ULDUAR_YOGG_SARON_SACRIFICE_TRANSFER_PCT = 30;

inline constexpr uint32 ULDUAR_YOGG_SARON_NOVA_RAID_COUNT = 3;

inline constexpr uint32 ULDUAR_YOGG_SARON_NOVA_WINDOW_MS = 10000;

inline constexpr float ULDUAR_YOGG_SARON_P1_CLOUD_FREE_RADIUS = 2.8f;
inline constexpr float ULDUAR_YOGG_SARON_P1_RANGED_STATION_RADIUS = 21.5f;
inline constexpr float ULDUAR_YOGG_SARON_P1_RANGED_BAND_TOLERANCE = 1.0f;
inline constexpr float ULDUAR_YOGG_SARON_P1_BACK_LINE_INNER_EDGE =
    ULDUAR_YOGG_SARON_P1_RANGED_STATION_RADIUS - ULDUAR_YOGG_SARON_P1_RANGED_BAND_TOLERANCE;

inline constexpr float ULDUAR_YOGG_SARON_CLOUD_ORBITS[] = {11.6f, 21.4f, 31.2f, 41.0f, 50.9f, 60.8f};
inline constexpr float ULDUAR_YOGG_SARON_CLOUD_SUMMON_REACH = 8.5f;

inline constexpr float ULDUAR_YOGG_SARON_P1_ROOM_RADIUS =
    ULDUAR_YOGG_SARON_CLOUD_ORBITS[5] + ULDUAR_YOGG_SARON_CLOUD_SUMMON_REACH;

inline constexpr float ULDUAR_YOGG_SARON_P1_DOOR_RADIUS = 120.0f;

inline constexpr float ULDUAR_YOGG_SARON_P1_LEASH = 6.5f;
inline constexpr float ULDUAR_YOGG_SARON_P1_LEASH_RELEASE = ULDUAR_YOGG_SARON_P1_CLOUD_FREE_RADIUS;

inline constexpr float ULDUAR_YOGG_SARON_P1_TANK_PULL_OFFSET = 1.5f;
inline constexpr float ULDUAR_YOGG_SARON_P1_TANK_PULL_ARRIVED = 1.0f;

inline constexpr float ULDUAR_YOGG_SARON_P1_PILE_LEASH =
    ULDUAR_YOGG_SARON_CLOUD_ORBITS[0] - ULDUAR_YOGG_SARON_CLOUD_SUMMON_REACH;
inline constexpr float ULDUAR_YOGG_SARON_P1_PILE_RELEASE = 2.0f;

inline constexpr float ULDUAR_YOGG_SARON_P1_TAUNT_RANGE = 30.0f;

inline constexpr float ULDUAR_YOGG_SARON_P1_SARA_NOVA_RADIUS = 15.0f;

inline constexpr float ULDUAR_YOGG_SARON_P1_PARK_HEALTH_PCT = 35.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_P1_NOVA_GAP_MS = 6000;

inline constexpr float ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT = 30.0f;

inline constexpr float ULDUAR_YOGG_SARON_P1_NOVA_CHAIN_RADIUS = 18.0f;

inline constexpr float ULDUAR_YOGG_SARON_P1_AOE_HOLD_RADIUS = 10.0f;

inline constexpr float ULDUAR_YOGG_SARON_P1_RANGED_STACK_RADIUS = 5.0f;
inline constexpr float ULDUAR_YOGG_SARON_P1_PARKED_STACK_SCALE = 1.5f;
inline constexpr float ULDUAR_YOGG_SARON_P1_STATION_CLOUD_RADIUS =
    ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS + ULDUAR_YOGG_SARON_P1_RANGED_STACK_RADIUS;

inline constexpr float ULDUAR_YOGG_SARON_SPACING_SEARCH_RADIUS = 25.0f;
inline constexpr float ULDUAR_YOGG_SARON_P1_DODGE_MARGIN = 1.5f;
inline constexpr float ULDUAR_YOGG_SARON_P1_DODGE_MARGIN_WALK = 4.0f;
inline constexpr float ULDUAR_YOGG_SARON_SPACING_MAX_FROM_MIDDLE = 35.0f;
inline constexpr float ULDUAR_YOGG_SARON_SWEEP_STEP = 2.0f;
inline constexpr float ULDUAR_YOGG_SARON_SWEEP_ANGLE_STEP = static_cast<float>(M_PI) / 8.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_SPACING_HOLD_MS = 3000;

inline constexpr float ULDUAR_YOGG_SARON_PET_TARGET_RADIUS = 40.0f;

inline constexpr float ULDUAR_YOGG_SARON_PET_LEFTOVER_SEARCH_RADIUS = 70.0f;
inline constexpr float ULDUAR_YOGG_SARON_PET_LEFTOVER_SPENT_PCT = 40.0f;
inline constexpr float ULDUAR_YOGG_SARON_PET_FAR_CORRUPTOR_PCT = 50.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_PET_AUTOCAST_RETRY_MS = 10000;

inline constexpr float ULDUAR_YOGG_SARON_CRUSH_RANGE = 25.0f;
inline constexpr float ULDUAR_YOGG_SARON_CRUSH_TRIGGER_ARC = 8.0f;
inline constexpr float ULDUAR_YOGG_SARON_CRUSH_CLEAR_ARC = 14.0f;

inline constexpr float ULDUAR_YOGG_SARON_CRUSHER_REACH_TRIGGER_RADIUS = 11.0f;
inline constexpr float ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS = 13.0f;
inline constexpr float ULDUAR_YOGG_SARON_CRUSHER_AREA_HOLD_SLACK = 2.0f;

inline constexpr float ULDUAR_YOGG_SARON_POWER_BREAK_SEARCH_RADIUS = 120.0f;
inline constexpr float ULDUAR_YOGG_SARON_POWER_BREAK_MELEE_SLACK = 2.5f;
inline constexpr float ULDUAR_YOGG_SARON_POWER_BREAK_ARRIVED_RADIUS = 1.5f;
inline constexpr float ULDUAR_YOGG_SARON_POWER_BREAK_OUT_RADIUS = 14.5f;
inline constexpr uint32 ULDUAR_YOGG_SARON_POWER_BREAK_OUT_MS = 5000;
inline constexpr uint32 ULDUAR_YOGG_SARON_POWER_BREAK_BEARINGS = 16;

inline constexpr uint32 ULDUAR_YOGG_SARON_STUN_EXIT_LEAD_MS = 4000;
inline constexpr float ULDUAR_YOGG_SARON_STUN_BRAIN_FLOOR_PCT = 35.0f;

inline constexpr float ULDUAR_YOGG_SARON_BRAIN_HOLD_PCT = 32.0f;
inline constexpr float ULDUAR_YOGG_SARON_BRAIN_DOT_STOP_PCT = 36.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_BRAIN_RESUME_MS = 8000;
inline constexpr uint32 ULDUAR_YOGG_SARON_BRAIN_FINISH_LEAD_MS = 5500;
inline constexpr float ULDUAR_YOGG_SARON_BRAIN_HOLD_GUARD_PCT = 31.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_BRAIN_HOLD_SEEN_MS = 2000;
inline constexpr float ULDUAR_YOGG_SARON_BRAIN_PHASE_3_SHARE = 0.3f;

inline constexpr float ULDUAR_YOGG_SARON_DEATH_RAY_TRIGGER_RADIUS = 9.0f;
inline constexpr float ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS = 14.0f;
inline constexpr float ULDUAR_YOGG_SARON_DEATH_RAY_DODGE_RADIUS = 9.0f;
inline constexpr float ULDUAR_YOGG_SARON_DEATH_RAY_DODGE_CLEAR_RADIUS = 11.0f;
inline constexpr float ULDUAR_YOGG_SARON_DEATH_RAY_LEG_LENGTH = 9.0f;
inline constexpr float ULDUAR_YOGG_SARON_DEATH_RAY_LEG_RADIUS = 6.0f;
inline constexpr float ULDUAR_YOGG_SARON_DEATH_RAY_LEG_CLEAR_RADIUS = 8.0f;
inline constexpr int32 ULDUAR_YOGG_SARON_DEATH_RAY_CAST_FINISH_MS = 500;
inline constexpr uint32 ULDUAR_YOGG_SARON_DEATH_RAY_CAST_CUT_SCAN_MS = 250;

inline constexpr float ULDUAR_YOGG_SARON_P2_SPACING_SEARCH_RADIUS = 35.0f;

inline constexpr float ULDUAR_YOGG_SARON_P2_SPACING_MAX_FROM_MIDDLE = 55.0f;

inline constexpr float ULDUAR_YOGG_SARON_BODY_KNOCKBACK_RADIUS = 13.3f;
inline constexpr float ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS = 15.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_HANDOVER_HOLD_MS = 6000;

inline constexpr float ULDUAR_YOGG_SARON_BODY_DETOUR_RADIUS = 24.0f;

inline constexpr float ULDUAR_YOGG_SARON_BRAIN_LINK_RANGE = 20.0f;
inline constexpr float ULDUAR_YOGG_SARON_BRAIN_LINK_CLOSE = 15.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_BRAIN_LINK_PAIR_TTL_MS = 3000;

inline constexpr float ULDUAR_YOGG_SARON_MALADY_DODGE_RADIUS = 14.0f;
inline constexpr float ULDUAR_YOGG_SARON_MALADY_CLEAR_RADIUS = 15.0f;
inline constexpr int32 ULDUAR_YOGG_SARON_MALADY_DODGE_MS = 3000;

inline constexpr float ULDUAR_YOGG_SARON_HAND_OF_PROTECTION_RANGE = 30.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_SQUEEZE_CLAIM_MS = 3000;

inline constexpr uint32 ULDUAR_YOGG_SARON_PORTAL_FIRST_WAVE_MS = 60000;
inline constexpr uint32 ULDUAR_YOGG_SARON_PORTAL_WAVE_PERIOD_MS = 80000;
inline constexpr uint32 ULDUAR_YOGG_SARON_PORTAL_WAVE_DEBOUNCE_MS = 30000;

inline constexpr uint32 ULDUAR_YOGG_SARON_PORTAL_FIRST_PLAN_MS = 16000;
inline constexpr uint32 ULDUAR_YOGG_SARON_PORTAL_SPREAD_LEAD_FLOOR_MS = 8000;
inline constexpr float ULDUAR_YOGG_SARON_PORTAL_SPREAD_LEAD_SAFETY = 2.0f;
inline constexpr float ULDUAR_YOGG_SARON_PORTAL_SEARCH_RADIUS = 100.0f;

inline constexpr float ULDUAR_YOGG_SARON_PORTAL_CLICK_RADIUS = 2.0f;

inline constexpr float ULDUAR_YOGG_SARON_PORTAL_LEG_LENGTH = 10.0f;
inline constexpr float ULDUAR_YOGG_SARON_PORTAL_LEG_TURN = static_cast<float>(M_PI) / 6.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_PORTAL_LEG_STEPS = 3;
inline constexpr uint32 ULDUAR_YOGG_SARON_PORTAL_LEG_HOLD_MS = 1500;

inline constexpr uint32 ULDUAR_YOGG_SARON_PORTAL_SPOTS_10MAN = 4;
inline constexpr uint32 ULDUAR_YOGG_SARON_PORTAL_SPOTS_25MAN = 10;

inline constexpr float ULDUAR_YOGG_SARON_LAUGHING_SKULL_RADIUS = 30.0f;

inline constexpr float ULDUAR_YOGG_SARON_FACING_TOLERANCE = 0.1f;

inline constexpr uint32 ULDUAR_YOGG_SARON_SKULL_HEADINGS = 16;

inline constexpr float ULDUAR_YOGG_SARON_SKULL_TARGET_TURN = 0.6981f;
inline constexpr float ULDUAR_YOGG_SARON_SKULL_TARGET_STEP = 0.0873f;

inline constexpr float ULDUAR_YOGG_SARON_ILLUSION_FACING_SEARCH_RADIUS = 15.0f;
inline constexpr float ULDUAR_YOGG_SARON_ILLUSION_FACING_RANGED_GAP = 3.0f;
inline constexpr float ULDUAR_YOGG_SARON_ILLUSION_FACING_HUNTER_GAP = 8.0f;

inline constexpr float ULDUAR_YOGG_SARON_SKULL_CLEAR_RADIUS = 5.0f;

inline constexpr float ULDUAR_YOGG_SARON_ILLUSION_HEALER_STATION_RADIUS = 10.0f;

inline constexpr float ULDUAR_YOGG_SARON_BRAIN_SPOT_ARRIVED_RADIUS = 3.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_EXIT_LEAD_FLOOR_MS = 3000;
inline constexpr float ULDUAR_YOGG_SARON_EXIT_LEAD_SAFETY = 1.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_POISON_CAST_MS = 3000;

inline constexpr float ULDUAR_YOGG_SARON_PHASE_3_STATION_RADIUS = 15.0f;
inline constexpr float ULDUAR_YOGG_SARON_PHASE_3_BESIDE_RADIUS = 3.0f;
inline constexpr uint8 ULDUAR_YOGG_SARON_PHASE_3_BESIDE_COUNT = 3;
inline constexpr float ULDUAR_YOGG_SARON_AREA_TAUNT_SPOT_RADIUS = 3.0f;
inline constexpr float ULDUAR_YOGG_SARON_PHASE_3_TANK_LEASH = 30.0f;
inline constexpr float ULDUAR_YOGG_SARON_PHASE_3_STACK_RADIUS = 5.0f;
inline constexpr uint8 ULDUAR_YOGG_SARON_PHASE_3_PILE_COUNT = 2;
inline constexpr float ULDUAR_YOGG_SARON_PILE_SHARE_LAST_YD = 15.0f;
inline constexpr float ULDUAR_YOGG_SARON_RIGHTEOUS_DEFENSE_RANGE = 40.0f;
inline constexpr float ULDUAR_YOGG_SARON_TAUNT_RUN_YD = 35.0f;

inline constexpr float ULDUAR_YOGG_SARON_PHASE_3_RANGED_CRUSHER_CLEARANCE = 18.0f;

inline constexpr float ULDUAR_YOGG_SARON_PHASE_3_MELEE_GUARDIAN_RANGE = 20.0f;

inline constexpr float ULDUAR_YOGG_SARON_CONSTRICTOR_MELEE_WALK = 7.0f;

inline constexpr float ULDUAR_YOGG_SARON_PHASE_3_GUARDIAN_FLOOR_PCT = 30.0f;
inline constexpr float ULDUAR_YOGG_SARON_GUARDIAN_WEAKENED_PCT = 10.0f;
inline constexpr float ULDUAR_YOGG_SARON_PHASE_3_BURN_PCT = 12.0f;

inline constexpr float ULDUAR_YOGG_SARON_PHASE_3_AREA_RADIUS = 8.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_PHASE_3_AREA_MIN_WORTH = 3;
inline constexpr float ULDUAR_YOGG_SARON_GUARDIAN_SPAWN_MIN_RANGE = 38.0f;
inline constexpr float ULDUAR_YOGG_SARON_GUARDIAN_COMBAT_REACH = 4.0f;
inline constexpr int32 ULDUAR_YOGG_SARON_PHASE_3_DOT_REFRESH_MS = 1000;
inline constexpr float ULDUAR_YOGG_SARON_COMBAT_REACH = 30.0f;

inline constexpr float ULDUAR_YOGG_SARON_TANK_THREAT_SWITCH_LEAD = 1.5f;
inline constexpr int32 ULDUAR_YOGG_SARON_TAUNT_CHAIN_LEAD_MS = 1000;

inline constexpr float ULDUAR_YOGG_SARON_GAZE_SAFE_SEPARATION = 1.1345f;
inline constexpr float ULDUAR_YOGG_SARON_GAZE_CLEAR_ARC = 1.6581f;

inline constexpr uint32 ULDUAR_YOGG_SARON_WALK_GIVE_UP_MS = 6000;
inline constexpr float ULDUAR_YOGG_SARON_WALK_ARRIVED_RADIUS = 5.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_WALK_RETRY_MS = 4000;

inline constexpr uint32 ULDUAR_YOGG_SARON_WALK_STALL_MS = 500;

inline constexpr float ULDUAR_YOGG_SARON_REPRISAL_STOP_PCT = 40.0f;
inline constexpr float ULDUAR_YOGG_SARON_REPRISAL_RESUME_PCT = 70.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_REPRISAL_ALL_IN_MS = 15000;

inline constexpr float ULDUAR_YOGG_SARON_REPRISAL_REGROUP_RANGE = 25.0f;
inline constexpr float ULDUAR_YOGG_SARON_REPRISAL_REGROUP_STOP = 15.0f;
inline constexpr float ULDUAR_YOGG_SARON_REPRISAL_REGROUP_SIGHT_STOP = 4.0f;

inline constexpr float ULDUAR_YOGG_SARON_STORMWIND_HELPER_RADIUS = 40.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_SHARE_LIFT_MS = 25000;

inline constexpr float ULDUAR_YOGG_SARON_STAGE_ARRIVED_RADIUS = 1.5f;

inline constexpr float ULDUAR_YOGG_SARON_STAGE_JOIN_RADIUS = 40.0f;

inline constexpr float ULDUAR_YOGG_SARON_INTERRUPT_SEARCH_RADIUS = 40.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_INTERRUPT_CLAIM_MS = 1500;

inline constexpr float ULDUAR_YOGG_SARON_BEACON_DRAG_SEARCH_RADIUS = 70.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_HEAL_WAIT_MS = 3000;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_DRAG_ARRIVED_RADIUS = 3.0f;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_AWAY_YD = 30.0f;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_TAUNT_RANGE = 30.0f;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_SHOT_FIT_YD = 36.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_TAUNT_CHECK_MS = 1500;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_TAUNT_LAND_MS = 1000;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_TAUNT_BOUNCE_MS = 300;

inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_PERIOD_MS = 45000;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_STAGE_LEAD_MS = 5000;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_STAGE_TIMEOUT_MS = 8000;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_STAGERS_10 = 1;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_STAGERS_25 = 3;

inline constexpr uint32 ULDUAR_YOGG_SARON_MARK_KICKERS = 2;
inline constexpr uint32 ULDUAR_YOGG_SARON_MARK_KICKER_READY_MS = 2000;

inline constexpr float ULDUAR_YOGG_SARON_BEACON_DANGER_HEALTH_PCT = 40.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_RETURN_MS = 8000;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_EXTERNAL_CLAIM_MS = 8000;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_PILE_RESET_GUARDIANS = 2;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_TANK_EXTERNAL_PCT = 50.0f;

inline constexpr float ULDUAR_YOGG_SARON_BEACON_HEAL_RADIUS = 20.0f;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_HEAL_SLACK = 5.0f;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_HEALABLE_PCT = 90.0f;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_SHOT_CLEAR_RADIUS = 26.0f;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_SHOT_CLEAR_SLACK = 1.5f;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_SHOT_SEARCH_RADIUS = 24.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_SHOT_SEARCH_MS = 500;
inline constexpr float ULDUAR_YOGG_SARON_MARK_RUN_SPEED = 12.0f;

inline constexpr int32 ULDUAR_YOGG_SARON_HEALING_CUT_PCT = -50;

inline constexpr float ULDUAR_YOGG_SARON_DRAIN_LIFE_HEALTH_PCT = 85.0f;

inline constexpr float ULDUAR_YOGG_SARON_TANK_SWAP_PCT = 50.0f;
inline constexpr float ULDUAR_YOGG_SARON_TANK_SWAP_TAKER_PCT = 70.0f;
inline constexpr float ULDUAR_YOGG_SARON_TANK_SWAP_DEFER_PCT = 35.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_TANK_SWAP_MIN_GUARDIANS = 3;
inline constexpr uint32 ULDUAR_YOGG_SARON_TANK_SWAP_MS = 8000;

inline constexpr float ULDUAR_YOGG_SARON_TANK_LOH_PCT = 20.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_TANK_LOH_CLAIM_MS = 3000;
inline constexpr uint32 ULDUAR_YOGG_SARON_TANK_REBIRTH_TRIES = 3;
inline constexpr uint32 ULDUAR_YOGG_SARON_TANK_REBIRTH_RETRY_MS = 15000;
inline constexpr uint32 ULDUAR_YOGG_SARON_TANK_REBIRTH_FORM_MS = 10000;
inline constexpr float ULDUAR_YOGG_SARON_TANK_LOH_RANGE = 40.0f;
inline constexpr float ULDUAR_YOGG_SARON_VIGILANCE_RANGE = 30.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_TANK_WRATH_LOCK_MS = 30000;

inline constexpr float ULDUAR_YOGG_SARON_SAVE_LINE_PCT = 13.0f;
inline constexpr float ULDUAR_YOGG_SARON_SAVE_FULL_PCT = 70.0f;
inline constexpr float ULDUAR_YOGG_SARON_SAVE_REACH = 8.0f;
inline constexpr float ULDUAR_YOGG_SARON_SAVE_SACRIFICE_PCT = 60.0f;
inline constexpr float ULDUAR_YOGG_SARON_SAVE_MANA_CHECK_PCT = 10.0f;
inline constexpr uint32 ULDUAR_YOGG_SARON_SAVE_SCAN_MS = 250;
inline constexpr uint32 ULDUAR_YOGG_SARON_SAVE_PASS_AFTER_MS = 2000;
inline constexpr uint32 ULDUAR_YOGG_SARON_SAVE_PASSED_MS = 3000;

inline constexpr uint32 ULDUAR_YOGG_SARON_KICK_LAST_RESORT_MS = 1500;
inline constexpr uint32 ULDUAR_YOGG_SARON_KICK_WAIT_MS = 1000;
inline constexpr uint32 ULDUAR_YOGG_SARON_KICK_NUDGE_MS = 2000;
inline constexpr int32 ULDUAR_YOGG_SARON_KICK_MIN_LEFT_MS = 1000;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_SHOT_LEFT_MS = 5500;
inline constexpr uint32 ULDUAR_YOGG_SARON_BEACON_FEIGN_DELAY_MS = 1000;
inline constexpr float ULDUAR_YOGG_SARON_DISTRACTING_SHOT_RANGE = 34.0f;
inline constexpr float ULDUAR_YOGG_SARON_BEACON_DETERRENCE_LEAD = 10.0f;

inline constexpr uint32 ULDUAR_YOGG_SARON_KEEPER_COUNT = 4;
inline constexpr uint32 ULDUAR_YOGG_SARON_ROAR_FIRST_MS = 30000;
inline constexpr uint32 ULDUAR_YOGG_SARON_ROAR_PERIOD_MS = 60000;
inline constexpr uint32 ULDUAR_YOGG_SARON_ROAR_PRESWITCH_MS = 10000;
inline constexpr uint32 ULDUAR_YOGG_SARON_ROAR_HANDOFF_MS = 500;

inline const std::vector<uint32> ULDUAR_YOGG_SARON_ILLUSION_MOBS = {
    NPC_INFLUENCE_TENTACLE, NPC_SUIT_OF_ARMOR,  NPC_DEATHSWORN_ZEALOT, NPC_RUBY_CONSORT,
    NPC_AZURE_CONSORT,      NPC_BRONZE_CONSORT, NPC_EMERALD_CONSORT,   NPC_OBSIDIAN_CONSORT};
inline const std::vector<uint32> YOGG_SARON_PLATFORM_TARGETS = {
    NPC_GUARDIAN_OF_YS,    NPC_CRUSHER_TENTACLE,         NPC_CONSTRICTOR_TENTACLE, NPC_CORRUPTOR_TENTACLE,
    NPC_IMMORTAL_GUARDIAN, NPC_MARKED_IMMORTAL_GUARDIAN, NPC_YOGG_SARON};
inline const std::vector<uint32> YOGG_SARON_BRAIN_LEVEL_TARGETS = []
{
    std::vector<uint32> targets = ULDUAR_YOGG_SARON_ILLUSION_MOBS;
    targets.push_back(NPC_BRAIN);
    return targets;
}();

inline const Position ULDUAR_YOGG_SARON_PORTAL_SPOTS[ULDUAR_YOGG_SARON_PORTAL_SPOTS_25MAN] = {
    Position(1964.60f, -42.71f, 325.08f), Position(1986.94f, -46.21f, 324.98f),
    Position(1989.50f, -6.70f, 325.08f),  Position(1965.52f, -8.09f, 324.95f),
    Position(2000.84f, -25.40f, 325.19f), Position(1960.22f, -26.14f, 325.01f),
    Position(1976.30f, -47.83f, 325.11f), Position(1997.69f, -37.46f, 325.04f),
    Position(1998.07f, -13.36f, 325.17f), Position(1976.99f, -3.96f, 325.17f)};

inline const Position ULDUAR_YOGG_SARON_MIDDLE = Position(1980.28f, -25.5868f, 329.397f);
inline const Position ULDUAR_YOGG_SARON_BOSS_ROOM_RESTORE_POINT =
    Position(1928.8923f, -24.871964f, 324.88956f, 6.247805f);
inline const Position ULDUAR_YOGG_SARON_STORMWIND_KEEPER_MIDDLE = Position(1927.1511f, 68.507256f, 242.37657f);
inline const Position ULDUAR_YOGG_SARON_ICECROWN_CITADEL_MIDDLE = Position(1925.6553f, -121.59296f, 239.98965f);
inline const Position ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_MIDDLE = Position(2104.5667f, -25.509348f, 242.64679f);
inline const Position ULDUAR_YOGG_SARON_BRAIN_ROOM_MIDDLE = Position(1980.1971f, -27.854689f, 236.06789f);

inline constexpr uint8 ULDUAR_YOGG_SARON_ICECROWN_CLUSTER_COUNT = 3;
inline const Position ULDUAR_YOGG_SARON_ICECROWN_CLUSTERS[ULDUAR_YOGG_SARON_ICECROWN_CLUSTER_COUNT] = {
    Position(1901.60f, -107.58f, 240.09f), Position(1916.27f, -137.88f, 240.07f),
    Position(1952.63f, -135.08f, 240.10f)};
inline const Position ULDUAR_YOGG_SARON_ICECROWN_STAGE_SPOT = Position(1952.10f, -73.62f, 240.008f);
inline const Position ULDUAR_YOGG_SARON_STORMWIND_STAGE_SPOT = Position(1955.17f, 18.87f, 239.721f);
inline const Position ULDUAR_YOGG_SARON_BRAIN_MELEE_SPOT = Position(1977.0f, -25.43f, 236.30f);
inline const Position ULDUAR_YOGG_SARON_BRAIN_WEST_SPOT = Position(1948.05f, -23.76f, 241.785f);
inline const Position ULDUAR_YOGG_SARON_BRAIN_SOUTH_SPOT = Position(1992.4f, -52.8f, 240.585f);
inline const Position ULDUAR_YOGG_SARON_BRAIN_NORTH_SPOT = Position(1994.6f, -0.1f, 240.292f);
inline const Position ULDUAR_YOGG_SARON_STORMWIND_KEEPER_ENTRANCE = Position(1954.06f, 21.66f, 239.71f);
inline const Position ULDUAR_YOGG_SARON_CHAMBER_OF_ASPECTS_ENTRANCE = Position(2048.63f, -25.5f, 239.72f);

inline const Position ULDUAR_YOGG_SARON_P1_RANGED_SPOT = Position(1958.78f, -25.587f, 324.889f);
inline const Position ULDUAR_YOGG_SARON_HANDOVER_TANK_SPOT = Position(1973.315f, -5.246f, 324.889f);
inline const Position ULDUAR_YOGG_SARON_PHASE_3_MELEE_SPOT = Position(1998.5377f, -22.90317f, 324.8895f);
inline const Position ULDUAR_YOGG_SARON_PHASE_3_RANGED_SPOT = Position(2018.7628f, -18.896868f, 327.07245f);
inline const Position ULDUAR_YOGG_SARON_PHASE_3_PILE_SPOTS[ULDUAR_YOGG_SARON_PHASE_3_PILE_COUNT] = {
    Position(1998.17f, -15.41f, 325.11f), Position(1998.10f, -30.39f, 324.97f)};
inline const std::vector<Position> ULDUAR_YOGG_SARON_PHASE_3_RANGED_STANDBY_SPOTS = {
    Position(2019.18f, -29.08f, 327.154f), Position(2015.72f, -9.16f, 327.155f),
    Position(2016.95f, -39.03f, 327.678f), Position(2010.26f, -0.55f, 327.291f)};
inline const Position ULDUAR_YOGG_SARON_PHASE_3_BESIDE_SPOTS[ULDUAR_YOGG_SARON_PHASE_3_BESIDE_COUNT] = {
    Position(1995.78f, -25.587f, 324.889f), Position(1995.252f, -21.575f, 324.889f),
    Position(1993.703f, -17.837f, 324.889f)};
inline const Position ULDUAR_YOGG_SARON_AREA_TAUNT_SPOT = Position(1996.3f, -23.6f, 324.889f);
inline const Position ULDUAR_YOGG_SARON_BEACON_DRAG_NORTH = Position(1983.68f, 13.27f, 327.472f);
inline const Position ULDUAR_YOGG_SARON_BEACON_DRAG_SOUTH = Position(1993.62f, -62.23f, 327.625f);
inline const Position ULDUAR_YOGG_SARON_BEACON_DRAG_NORTHEAST = Position(2017.05f, 5.26f, 328.781f);
inline const Position ULDUAR_YOGG_SARON_BEACON_STAGE_NORTH = Position(1990.94f, -4.40f, 325.104f);
inline const Position ULDUAR_YOGG_SARON_BEACON_STAGE_SOUTH = Position(1996.06f, -42.75f, 324.889f);
inline const Position ULDUAR_YOGG_SARON_BEACON_STAGE_NORTHEAST = Position(2009.52f, -6.19f, 326.989f);

enum YoggSaronRoom : uint32
{
    YOGG_SARON_ROOM_NONE = 0,
    YOGG_SARON_ROOM_ARENA = 1,
    YOGG_SARON_ROOM_STORMWIND = 2,
    YOGG_SARON_ROOM_ICECROWN = 3,
    YOGG_SARON_ROOM_CHAMBER = 4,
    YOGG_SARON_ROOM_BRAIN = 5,
};

enum YoggSaronPortalIntent : uint32
{
    YOGG_SARON_PORTAL_NOT_TEAM = 0,
    YOGG_SARON_PORTAL_WAITING = 1,
    YOGG_SARON_PORTAL_SPREADING = 2,
    YOGG_SARON_PORTAL_HOLDING = 3,
    YOGG_SARON_PORTAL_LATE = 4,
};

struct YoggSaronPortalPlan
{
    uint32 ms = 0;
    YoggSaronPortalIntent intent = YOGG_SARON_PORTAL_NOT_TEAM;
    Position spot;

    bool OnTheWay() const { return intent == YOGG_SARON_PORTAL_SPREADING || intent == YOGG_SARON_PORTAL_LATE; }
};

struct YoggSaronPassReads
{
    Player* bot = nullptr;
    uint32 passId = 0;
    std::unordered_map<uint32, ObjectGuid> creatures;
    std::optional<bool> sanityDue;
    std::optional<bool> tentaclesCleared;
    std::optional<bool> leaveBrainLevel;
    std::optional<bool> platformTentacle;
    std::optional<std::size_t> skullsInArc;
    std::optional<std::optional<Position>> healerStation;
    std::optional<uint32> phase;
    std::optional<YoggSaronPortalPlan> portalPlan;
};

YoggSaronPassReads* YoggSaronPassReadsFor(Player* bot);

template <class Read, class Find>
Read InPass(Player* bot, std::optional<Read> YoggSaronPassReads::* known, Find const& find)
{
    YoggSaronPassReads* reads = YoggSaronPassReadsFor(bot);
    return reads ? Once(reads->*known, find) : find();
}

class YoggSaronReadOnce
{
public:
    explicit YoggSaronReadOnce(Player* bot);
    ~YoggSaronReadOnce();
    YoggSaronReadOnce(YoggSaronReadOnce const&) = delete;

private:
    YoggSaronPassReads _reads;
    YoggSaronPassReads* const _outer;
};

uint32 YoggSaronPhase(Player* bot);
bool YoggSaronEncounterActive(Player* bot);
bool YoggSaronInPhase1(Player* bot);
bool YoggSaronInPhase2(Player* bot);
bool YoggSaronInPhase3(Player* bot);
bool YoggSaronBeforePhase3(Player* bot);
bool YoggSaronPastPhase1(Player* bot);

Creature* YoggSaronNearestCreature(Player* bot, uint32 entry);
Creature* YoggSaronFindNearestCreature(Player* bot, uint32 entry);
Creature* LivingYogg(Player* bot);
Creature* LivingBrain(Player* bot);
GameObject* YoggSaronNearestDoor(Player* bot, uint32 entry);
std::vector<Creature*> LivingAround(Player* bot, std::vector<uint32> const& entries, float radius);
std::vector<Creature*> LivingAround(Player* bot, WorldObject* center, std::vector<uint32> const& entries, float radius);
Creature* NearestLiving(Player* bot, uint32 entry, float radius);
bool IsImmortalGuardian(Unit const* unit);

YoggSaronRoom YoggSaronRoomOf(Player* player);
bool IsIllusionRoom(YoggSaronRoom room);
Position const* YoggSaronRoomMiddle(Player* player);
bool YoggSaronOnBrainLevel(Player* player);
bool OnPlatformLevel(WorldObject const* object);
bool YoggSaronAbovePlatform(Unit* unit);

float FromMiddle(WorldObject const* object);
float EdgeFromMiddle(WorldObject const* object);
bool YoggSaronGuardianCountsForSara(Unit* guardian);
bool YoggSaronGuardianOnTheStack(Unit* guardian);
bool YoggSaronInPhase1Room(Player* bot);
bool YoggSaronInPhase1Approach(Player* bot);
bool YoggSaronInBodyKnockback(Player* player);

bool YoggSaronRouteClearOfBody(Player* bot, float x, float y);
bool YoggSaronBodyDetour(Player* bot, Position const& destination, Position& waypoint);
Position YoggSaronBodyRoute(Player* bot, Position const& spot);

bool YoggSaronRouteClearOfDeathRays(Player* bot, std::vector<Position> const& rays, float x, float y);
bool YoggSaronWalkMeetsDeathRay(Player* bot, float x, float y);
bool YoggSaronHoldWalkForDeathRay(Player* bot);
bool YoggSaronDeathRayNear(Player* bot);
std::vector<YoggSaronRayLeg::Leg> YoggSaronDeathRayLegs(Player* bot, float radius);
bool YoggSaronDeathRayComing(Player* bot);
std::vector<Position> YoggSaronEndingMaladies(Player* bot);

bool IsYoggSaronBot(Player* player);
bool YoggSaronHelpless(Player* member);
bool YoggSaronHealerTargetless(Player* bot);
bool YoggSaronPlatformIdle(Player* bot);
void YoggSaronCancelAbilityLock(Player* bot);
uint32 YoggSaronSanityOf(Player* player);
float YoggSaronHeadingGap(float from, float to);
bool TurnTo(Player* bot, float heading);

LastMovement& BookedWalk(Player* bot);
uint32 SpellIdOf(Player* bot, std::string const& spell);
bool PowerCovers(Player* player, SpellInfo const* info);
bool TryCast(Player* bot, char const* spell, Unit* target);
void ClearTarget(Player* bot);
void StopMinionsOn(Player* bot, Unit* target);
bool ScanDue(uint32& lastMs, uint32 intervalMs);
}

#endif
