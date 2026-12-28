/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_EOEDATA_H
#define PLAYERBOTS_EOEDATA_H
#include "Common.h"
#include "RaidGeometry.h"
#include <cmath>

enum EyeOfEternityIDs
{
    NPC_MALYGOS                         = 28859,
    NPC_POWER_SPARK                     = 30084,
    NPC_NEXUS_LORD                      = 30245,
    NPC_SCION_OF_ETERNITY               = 30249,
    NPC_WYRMREST_SKYTALON               = 30161,
    NPC_ARCANE_OVERLOAD                 = 30282,
    NPC_SURGE_OF_POWER                  = 30334,
    NPC_STATIC_FIELD                    = 30592,
    NPC_HOVER_DISK                      = 30248,

    SPELL_HASTE                         = 57060,

    SPELL_ARCANE_BREATH_10              = 56272,
    SPELL_ARCANE_BREATH_25              = 60072,
    SPELL_POWER_SPARK_GROUND_BUFF       = 55852,

    SPELL_BANISH_RANK_1                 = 710,
    SPELL_BANISH_RANK_2                 = 18647,
    SPELL_DEATH_GRIP                    = 49576,
    SPELL_CHAINS_OF_ICE                 = 45524,
    SPELL_LUST_EXHAUSTION               = 57723,
    SPELL_LUST_SATED                    = 57724,
    SPELL_FELGUARD_INTERCEPT_RANK_1     = 30151,
    SPELL_GHOUL_GNAW                    = 47481,
    SPELL_HUNTER_PET_CHARGE             = 61685,
    SPELL_HUNTER_PET_SWOOP              = 52825,

    SPELL_ARCANE_OVERLOAD_AURA          = 56432,
    SPELL_ARCANE_OVERLOAD_PROTECTION    = 56438,
    SPELL_SURGE_OF_POWER_P2             = 56505,

    SPELL_FLAME_SPIKE                   = 56091,
    SPELL_ENGULF_IN_FLAMES              = 56092,
    SPELL_REVIVIFY                      = 57090,
    SPELL_LIFE_BURST                    = 57143,
    SPELL_FLAME_SHIELD                  = 57108,
};

inline constexpr uint32 EOE_MAP_ID = 616;
inline constexpr uint8 EOE_RAID_SIZE_10MAN = 10;
inline constexpr uint8 EOE_RAID_SIZE_25MAN = 25;
inline constexpr uint32 EOE_DATA_MALYGOS = 0;
inline constexpr int32 EOE_DATA_FIRST_SURGE_TARGET_GUID = 14;
inline constexpr uint8 EOE_NUM_MAX_SURGE_TARGETS = 3;

inline constexpr float EOE_TWO_PI = 2.0f * static_cast<float>(M_PI);
inline constexpr float EOE_DIRECTION_EPSILON = 0.01f;

inline constexpr uint32 EOE_LATCH_STALE_MS = 5 * MINUTE * IN_MILLISECONDS;

inline constexpr RaidRows::Point MALYGOS_CENTER_POSITION = {754.395f, 1301.27f};
inline constexpr float MALYGOS_PLATFORM_Z = 266.10f;
inline constexpr float MALYGOS_LANDING_ANGLES[] = {-2.3729f, 0.8117f, 2.3467f, -0.7783f};
inline constexpr float MALYGOS_LANDING_OFFSET = 35.0f;
inline constexpr float MALYGOS_LANDING_MS_PER_YARD = 69.0f;
inline constexpr uint32 MALYGOS_LANDING_DROP_MS = 1900;

inline constexpr float MALYGOS_ANTIFALL_RADIUS = 30.0f;
inline constexpr float MALYGOS_ANTIFALL_INSET = 3.0f;

inline constexpr float MALYGOS_MAINTANK_OFFSET = 46.0f;
inline constexpr float MALYGOS_STACK_OFFSET = 12.0f;
inline constexpr float MALYGOS_HUNTER_OFFSET = -14.0f;
inline constexpr float MALYGOS_P1_POSITION_TOLERANCE = 5.0f;
inline constexpr float MALYGOS_MELEE_HOLD_DISTANCE = 15.0f;
inline constexpr float MALYGOS_FLANK_LATERAL = 24.0f;
inline constexpr float MALYGOS_FLANK_TOLERANCE = 3.0f;
inline constexpr float MALYGOS_PLATFORM_SPOT_RADIUS = 47.0f;
inline constexpr float NEXUS_LORD_GROUNDED_HEIGHT = 4.0f;
inline constexpr float HEALER_ADD_REACH_MARGIN = 8.0f;
inline constexpr float SET_BEHIND_DEGREES = 108.0f;
inline constexpr uint32 MALYGOS_SUMMON_RETRY_MS = 1000;

inline constexpr float MALYGOS_THREAT_CAP = 0.9f;
inline constexpr float MALYGOS_THREAT_RELEASE = 0.8f;
inline constexpr float MALYGOS_AREA_THREAT_REACH = 30.0f;

inline constexpr float MALYGOS_BREATH_RANGE = 40.0f;
inline constexpr float MALYGOS_BREATH_HALF_ANGLE = static_cast<float>(M_PI) / 6.0f;

inline constexpr float MALYGOS_NEAREST_STAND = 11.0f;

inline constexpr float POWER_SPARK_POOL_SHIFT = 5.0f;
inline constexpr float POWER_SPARK_POOL_TAKE_MARGIN = 0.5f;
inline constexpr float POWER_SPARK_POOL_TOLERANCE = 2.0f;
inline constexpr float POWER_SPARK_POOL_MELEE_MARGIN = 0.5f;
inline constexpr float POWER_SPARK_POOL_CLEARANCE = 15.0f;
inline constexpr float POWER_SPARK_POOL_STACK_REACH = 25.0f;
inline constexpr float POWER_SPARK_POOL_CONE_MARGIN = static_cast<float>(M_PI) / 36.0f;
inline constexpr uint32 POWER_SPARK_POOL_MIN_MS = 5000;

inline constexpr float POWER_SPARK_BUFF_RADIUS = 12.0f;
inline constexpr float POWER_SPARK_GRIP_OFFSET = 4.5f;
inline constexpr float POWER_SPARK_GRIP_TOLERANCE = 2.0f;
inline constexpr float POWER_SPARK_GRIP_ENGAGE_RADIUS = 45.0f;
inline constexpr float POWER_SPARK_GRIP_SAFE_BOSS_DISTANCE = POWER_SPARK_BUFF_RADIUS + 6.0f;
inline constexpr float POWER_SPARK_MELEE_STICKY = 3.0f;
inline constexpr float POWER_SPARK_SNARE_RADIUS = 15.0f;

inline constexpr float MALYGOS_PHASE_2_HEALTH_PCT = 50.0f;
inline constexpr uint32 MALYGOS_FIRST_VORTEX_MS = 30000;
inline constexpr uint32 MALYGOS_VORTEX_INTERVAL_MS = 60000;

inline constexpr uint32 SPEED_KILL_PLAN_MS = 50;
inline constexpr uint32 SPEED_KILL_ROSTER_MS = 500;
inline constexpr uint32 SPEED_KILL_PULSE_MS = 50;
inline constexpr uint32 SPEED_KILL_IDLE_PULSE_MS = 250;
inline constexpr uint32 SPEED_KILL_PULSE_LEAD_MS = 1500;
inline constexpr uint32 SPEED_KILL_PULSE_LOST_MS = 1000;

inline constexpr uint8 SPEED_KILL_MIN_WARLOCKS = 2;
inline constexpr uint8 SPEED_KILL_FULL_WARLOCKS = 3;
inline constexpr uint8 SPEED_KILL_FLOOR_POOLS = 3;
inline constexpr uint32 SPEED_KILL_SHORTAGE_MS = 1000;
inline constexpr uint32 SPEED_KILL_ANY_POOLS_MS = 5 * MINUTE * IN_MILLISECONDS;

inline constexpr float SPEED_KILL_TANK_OFFSET = 23.0f;
inline constexpr float SPEED_KILL_POOL_OFFSET = -20.0f;
inline constexpr float SPEED_KILL_KNIGHT_OFFSET = -21.0f;
inline constexpr float SPEED_KILL_HEALER_OFFSET = -8.0f;
inline constexpr float SPEED_KILL_HUNTER_OFFSET = -28.0f;
inline constexpr float SPEED_KILL_FLANK_LATERAL = -25.0f;
inline constexpr float SPEED_KILL_SIDE_ANGLE = 2.0f * static_cast<float>(M_PI) / 3.0f;
inline constexpr float SPEED_KILL_SIDE_DISTANCE = 23.5f;
inline constexpr float SPEED_KILL_SIDE_RADIUS = 28.0f;
inline constexpr float SPEED_KILL_STAND_RADIUS = 40.0f;
inline constexpr float SPEED_KILL_TANK_TOLERANCE = 1.0f;
inline constexpr float SPEED_KILL_POOL_TOLERANCE = 1.5f;
inline constexpr float SPEED_KILL_KNIGHT_TOLERANCE = 0.5f;
inline constexpr float SPEED_KILL_HEALER_TOLERANCE = 3.0f;
inline constexpr float SPEED_KILL_MELEE_DISTANCE = 19.0f;
inline constexpr float SPEED_KILL_MELEE_SLIDE = 14.0f;
inline constexpr float SPEED_KILL_MELEE_BURN_SLIDE = 4.0f;
inline constexpr uint32 SPEED_KILL_STAND_LEAD_MS = 400;

inline constexpr float SPEED_KILL_SPOT_RADIUS = 8.0f;
inline constexpr float SPEED_KILL_ON_SPOT_RADIUS = 6.0f;
inline constexpr float SPEED_KILL_ON_SPOT_SHARE = 0.7f;
inline constexpr float SPEED_KILL_SPLASH_REACH = 22.0f;

inline constexpr float SPEED_KILL_GRIP_REACH = 31.0f;
inline constexpr float SPEED_KILL_GRIP_STEP = 3.0f;
inline constexpr float SPEED_KILL_GRIP_STAND_REACH = 30.5f;
inline constexpr float SPEED_KILL_GRIP_WINDOW = 8.0f;
inline constexpr float SPEED_KILL_GRIP_STAND = 2.5f;
inline constexpr float SPEED_KILL_FLIGHT_CLEARANCE = 14.0f;
inline constexpr float SPEED_KILL_FLIGHT_SLACK = 1.0f;
inline constexpr float SPEED_KILL_CHAINS_REACH = 18.0f;
inline constexpr float SPEED_KILL_CHAINS_STAND_REACH = 17.0f;
inline constexpr float SPEED_KILL_CHAINS_FAR = 25.0f;
inline constexpr int32 SPEED_KILL_CHAINS_SLOW_PCT = 80;
inline constexpr float SPEED_KILL_NOVA_REACH = 9.0f;
inline constexpr float SPEED_KILL_STUN_REACH = 11.0f;
inline constexpr float SPEED_KILL_BANISH_STAND_REACH = 28.5f;
inline constexpr float SPEED_KILL_WALK_BANISH_NEAR = 22.0f;
inline constexpr float SPEED_KILL_WALK_BANISH_FAR = 30.0f;
inline constexpr float SPEED_KILL_WALK_BANISH_LATEST = 12.8f;
inline constexpr float SPEED_KILL_FORWARD_FROM = 70.0f;
inline constexpr float SPEED_KILL_REGRIP_DISTANCE = 16.0f;
inline constexpr float SPEED_KILL_LATE_REGRIP_DISTANCE = 14.0f;
inline constexpr uint8 SPEED_KILL_LATE_REGRIP_LANDINGS = 2;
inline constexpr float SPEED_KILL_RELEASE_GRIP_DISTANCE = 17.0f;
inline constexpr float SPEED_KILL_GRIP_NEAREST = 14.0f;
inline constexpr float SPEED_KILL_LEAK_DISTANCE = 17.0f;
inline constexpr float SPEED_KILL_STRAY_DISTANCE = 32.0f;
inline constexpr float SPEED_KILL_SPARK_SPEED = 5.2f;
inline constexpr float SPEED_KILL_SPARK_TOP_SPEED = 5.5f;

inline constexpr uint32 SPEED_KILL_GRIP_FLIGHT_MS = 900;
inline constexpr uint32 SPEED_KILL_GRIP_WAIT_MS = 100;
inline constexpr uint32 SPEED_KILL_GRIP_MISS_MS = 300;
inline constexpr uint32 SPEED_KILL_GRIP_LAND_MS = 700;
inline constexpr uint32 SPEED_KILL_HELPER_FROM_MS = 600;
inline constexpr uint32 SPEED_KILL_REFRESH_LAG_MS = 200;
inline constexpr uint32 SPEED_KILL_EARLY_END_MS = 300;
inline constexpr uint32 SPEED_KILL_VORTEX_COVER_MS = 17500;
inline constexpr uint32 SPEED_KILL_VORTEX_RENEW_FROM_MS = 12300;
inline constexpr uint32 SPEED_KILL_VORTEX_RENEW_UNTIL_MS = 3500;
inline constexpr uint32 SPEED_KILL_VORTEX_GUARD_MS = 500;
inline constexpr uint32 SPEED_KILL_VORTEX_UNCHAINED_MS = 5000;
inline constexpr uint32 SPEED_KILL_VORTEX_DOWN_MS = 16000;
inline constexpr uint32 SPEED_KILL_VORTEX_AHEAD_MS = 10000;
inline constexpr uint32 SPEED_KILL_VORTEX_LATE_MS = 500;
inline constexpr uint32 SPEED_KILL_VORTEX_GRIP_MS = 800;
inline constexpr uint32 SPEED_KILL_VORTEX_LAND_MS = 400;
inline constexpr uint32 SPEED_KILL_FETCH_VORTEX_MS = 6000;
inline constexpr uint32 SPEED_KILL_BRING_VORTEX_MS = 10000;
inline constexpr uint32 SPEED_KILL_FETCH_MIN_LEFT_MS = 3000;
inline constexpr uint32 SPEED_KILL_RUNE_LEAD_MS = 10000;
inline constexpr uint32 SPEED_KILL_CAST_MARGIN_MS = 200;
inline constexpr uint32 SPEED_KILL_DOOM_WAIT_MS = 1500;

inline constexpr uint32 POWER_SPARK_POOL_MS = 60000;
inline constexpr uint32 SPEED_KILL_SWAP_KILL_MS = 2500;
inline constexpr uint32 SPEED_KILL_SWAP_LAND_MS = 4500;
inline constexpr uint32 SPEED_KILL_SWAP_LATEST_MS = 3500;
inline constexpr uint32 SPEED_KILL_SWAP_LEAD_MS = 5000;
inline constexpr uint32 SPEED_KILL_SWAP_SIDE_MS = 4000;
inline constexpr float SPEED_KILL_RUN_SPEED = 7.0f;

inline constexpr float SPEED_KILL_STOP_HEALTH_PCT = 55.0f;
inline constexpr float SPEED_KILL_TANK_STOP_HEALTH_PCT = 52.0f;
inline constexpr uint32 SPEED_KILL_RELEASE_VORTEX_MS = 12000;
inline constexpr uint32 SPEED_KILL_WAITED_VORTEX_MS = 30000;
inline constexpr uint32 SPEED_KILL_LAST_CALL_MS = 3000;
inline constexpr uint32 SPEED_KILL_POOL_LEFT_MS = 25000;
inline constexpr uint32 SPEED_KILL_BURN_MIN_MS = 1000;
inline constexpr uint32 SPEED_KILL_RELEASE_GAP_MS = 1500;
inline constexpr uint32 SPEED_KILL_BURN_MAX_MS = 10000;
inline constexpr uint32 SPEED_KILL_BURN_LONG_MS = 10000;

inline constexpr uint32 SPEED_KILL_OPENING_MS = 20000;
inline constexpr float SPEED_KILL_OPENING_THREAT_CAP = 0.5f;
inline constexpr float SPEED_KILL_OPENING_THREAT_RELEASE = 0.4f;

inline constexpr uint32 SPEED_KILL_SHORT_COOLDOWN_MS = 90000;
inline constexpr uint32 SPEED_KILL_SHORT_COOLDOWN_UNTIL_MS = 60000;
inline constexpr uint32 SPEED_KILL_BURST_RETRY_MS = 1000;
inline constexpr uint32 SPEED_KILL_PET_STUNS_MS = 1000;

inline constexpr uint32 SPEED_KILL_ADDS_OPEN_MS = 50000;
inline constexpr uint32 SPEED_KILL_ADDS_POOL_LEFT_MS = 1000;
inline constexpr float SPEED_KILL_ADDS_TOLERANCE = 3.0f;
inline constexpr float SPEED_KILL_ADDS_RING = 20.0f;
inline constexpr float SPEED_KILL_ADDS_REACH_MARGIN = 4.0f;
inline constexpr float SPEED_KILL_ADDS_REAIM = 4.0f;
inline constexpr float SPEED_KILL_SHELTER_HEALTH_PCT = 50.0f;
inline constexpr float SPEED_KILL_UNSHELTER_HEALTH_PCT = 80.0f;
inline constexpr float SPEED_KILL_HEALER_BUBBLE_REACH = 36.0f;
inline constexpr float SPEED_KILL_FINISH_HEALTH_PCT = 1.0f;

inline constexpr float SPEED_KILL_NOTICE_RADIUS = 60.0f;
inline constexpr uint32 SPEED_KILL_NOTICE_LOOK_MS = 1000;
inline constexpr uint32 SPEED_KILL_NOTICE_STABLE_MS = 8000;

inline constexpr float BUBBLE_SEARCH_RADIUS = 60.0f;
inline constexpr float BUBBLE_SHRINK_PER_TICK = 0.02f;
inline constexpr float BUBBLE_MIN_USABLE_FACTOR = 0.35f;

inline constexpr float DISK_APPROACH_REACH = 3.0f;
inline constexpr float DISK_APPROACH_TOLERANCE = 2.0f;
inline constexpr float DISK_MAX_WALK_DISTANCE = 40.0f;
inline constexpr float DISK_DISMOUNT_MAX_HEIGHT = 5.0f;

inline constexpr float EOE_SURGE_SEARCH_RADIUS = 100.0f;
inline constexpr float SURGE_BEAM_CLEAR_DISTANCE = 12.0f;
inline constexpr float SURGE_BEAM_SIDESTEP = 6.0f;

inline constexpr float ARCANE_PULSE_RADIUS = 30.0f;
inline constexpr float DRAKE_STACK_RADIUS = ARCANE_PULSE_RADIUS + 15.0f;
inline constexpr float MALYGOS_P3_BOSS_Z = MALYGOS_PLATFORM_Z - 5.0f;
inline constexpr float DRAKE_STACK_ANGLE = -static_cast<float>(M_PI_2);
inline constexpr float DRAKE_STACK_TOLERANCE = 10.0f;
inline constexpr uint32 DRAKE_STACK_RECALC_MS = 300;
inline constexpr float DRAKE_APPROACH_ARC = static_cast<float>(M_PI) / 3.0f;
inline constexpr uint8 DRAKE_RING_HEADINGS = 24;
inline constexpr float DRAKE_DESTINATION_EPSILON = 2.0f;

inline constexpr float DRAKE_ATTACK_RANGE = 55.0f;
inline constexpr float DRAKE_FORMUP_RADIUS = 20.0f;
inline constexpr float DRAKE_FORMUP_SPREAD = 15.0f;

inline constexpr uint8 DRAKE_HEALERS_25MAN = 5;
inline constexpr uint8 DRAKE_HEALERS_10MAN = 2;
inline constexpr uint8 DRAKE_LIFE_BURST_COMBO = 5;
inline constexpr uint8 DRAKE_ENGULF_COMBO = 3;
inline constexpr uint8 DRAKE_ENGULF_SURGE_COMBO = 2;
inline constexpr uint32 DRAKE_LIFE_BURST_BUFF_MS = 25000;
inline constexpr uint32 DRAKE_LIFE_BURST_REFRESH_MS = 5000;
inline constexpr uint32 DRAKE_BURST_STAGGER_MS = 1500;
inline constexpr uint8 DRAKE_BURST_HEALTH_PCT = 90;
inline constexpr uint8 DRAKE_BURST_EMERGENCY_PCT = 30;
inline constexpr uint32 DRAKE_LIFE_BURST_HEAL = 5000;
inline constexpr uint32 DRAKE_HOLD_ENERGY_FLOOR = 75;

inline constexpr uint32 SURGE_BEAM_DELAY_MS = 3000;
inline constexpr uint32 SURGE_BEAM_END_MS = 6000;
inline constexpr uint32 SURGE_CYCLE_MS = 7000;
inline constexpr uint32 DRAKE_SHIELD_BASE_MS = 1000;
inline constexpr uint32 DRAKE_SHIELD_MS_PER_COMBO = 1000;
inline constexpr uint8 DRAKE_SHIELD_MAX_COMBO = 3;
inline constexpr uint8 DRAKE_SHIELD_RESERVE_COMBO = 1;
inline constexpr uint32 DRAKE_FIXATE_GAP_MS = 2000;

inline constexpr float STATIC_FIELD_SAFE_RADIUS = 32.0f;
inline constexpr float STATIC_FIELD_CLEARANCE = STATIC_FIELD_SAFE_RADIUS + DRAKE_STACK_TOLERANCE;

#endif
