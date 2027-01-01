/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONCOMMON_H
#define PLAYERBOTS_ULDALGALONCOMMON_H

#include "Define.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "Position.h"
#include "RaidFight.h"
#include "RaidRows.h"
#include "UldData.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

class Creature;
class LastMovement;
class Spell;
class SpellInfo;

namespace UldAlgalon
{
using namespace RaidRows;

struct AlgalonEncounterState;
struct AlgalonScanUnit;

enum UlduarAlgalonIds
{
    PB_NPC_ALGALON = 32871,
    PB_NPC_LIVING_CONSTELLATION = 33052,
    PB_NPC_COLLAPSING_STAR = 32955,
    PB_NPC_BLACK_HOLE = 32953,
    PB_NPC_WORM_HOLE = 34099,
    PB_NPC_UNLEASHED_DARK_MATTER = 34097,
    NPC_ALGALON_ASTEROID_TARGET_1 = 33104,
    NPC_ALGALON_ASTEROID_TARGET_2 = 33105,
    SPELL_ALGALON_BIG_BANG = 64443,
    SPELL_ALGALON_BIG_BANG_25 = 64584,
    SPELL_ALGALON_PHASE_PUNCH = 64412,
    SPELL_ALGALON_PAIN_SUPPRESSION = 33206,
    SPELL_ALGALON_GUARDIAN_SPIRIT = 47788,
    SPELL_ALGALON_HAND_OF_SACRIFICE = 6940,
    SPELL_ALGALON_DISPERSION = 47585,
    SPELL_ALGALON_FORBEARANCE = 25771,
    SPELL_ALGALON_AVENGING_WRATH_MARKER = 61987,
    SPELL_ALGALON_BERSERK = 47008,
    SPELL_ALGALON_HAND_OF_RECKONING = 62124,
    SPELL_ALGALON_RIGHTEOUS_DEFENSE = 31789,
    SPELL_ALGALON_WEAKENED_SOUL = 6788,
    SPELL_ALGALON_ICE_BLOCK = 45438,
    SPELL_ALGALON_DIVINE_SHIELD = 642,
    SPELL_ALGALON_CLOAK_OF_SHADOWS = 31224,
    SPELL_ALGALON_ANTI_MAGIC_SHELL = 48707,
    SPELL_ALGALON_COLLAPSE = 62018,
    SPELL_ALGALON_AURA_MASTERY = 31821,
    SPELL_ALGALON_DIVINE_SACRIFICE = 64205,
    SPELL_ALGALON_DIVINE_GUARDIAN = 70940,
    SPELL_ALGALON_DIVINE_GUARDIAN_RANK_1 = 53527,
    SPELL_ALGALON_DIVINE_GUARDIAN_RANK_2 = 53530,
    SPELL_ALGALON_EXPLOSIVE_SHOT_TICK = 53352,
    SPELL_ALGALON_JUDGEMENT_OF_LIGHT = 20185,
    SPELL_ALGALON_JUDGEMENT_OF_WISDOM = 20186,
    SPELL_ALGALON_DRUID_BERSERK = 50334,
    SPELL_ALGALON_POWER_WORD_FORTITUDE = 1243,
    SPELL_ALGALON_PRAYER_OF_FORTITUDE = 21562,
    SPELL_ALGALON_MARK_OF_THE_WILD = 1126,
    SPELL_ALGALON_GIFT_OF_THE_WILD = 21849,
    SPELL_ALGALON_BLESSING_OF_KINGS = 20217,
    SPELL_ALGALON_GREATER_BLESSING_OF_KINGS = 25898,
};

inline constexpr uint32 ULDUAR_ALGALON_EXPLOSIVE_SHOT_FAMILY_FLAG_1 = 0x80000000;

inline constexpr float ULDUAR_ALGALON_ROOM_RADIUS = 47.0f;
inline constexpr float ULDUAR_ALGALON_MELEE_REACH = 11.83f;
inline constexpr float ULDUAR_ALGALON_ROOM_Z_MIN = 410.0f;
inline constexpr float ULDUAR_ALGALON_ROOM_Z_MAX = 425.0f;
inline constexpr float ULDUAR_ALGALON_FLOOR_Z = 417.3211f;
inline constexpr float ULDUAR_ALGALON_SCAN_RADIUS = 70.0f;

inline constexpr float ULDUAR_ALGALON_SHELTER_RADIUS = 6.0f;
inline constexpr float ULDUAR_ALGALON_SHELTER_IN_RADIUS = ULDUAR_ALGALON_SHELTER_RADIUS - 1.5f;
inline constexpr int32 ULDUAR_ALGALON_FIELD_PULSE_MS = 1000;
inline constexpr float ULDUAR_ALGALON_HOLE_EXIT_RADIUS = 8.0f;
inline constexpr float ULDUAR_ALGALON_HOLE_PATH_CLEARANCE = 7.5f;
inline constexpr float ULDUAR_ALGALON_HOLE_DETOUR_RADIUS = 9.5f;
inline constexpr float ULDUAR_ALGALON_FIELD_PATH_CLEARANCE = 6.3f;
inline constexpr float ULDUAR_ALGALON_FIELD_STAND_CLEARANCE = 7.5f;

inline constexpr float ULDUAR_ALGALON_BLACK_HOLE_KITE_OFFSET = 8.0f;
inline constexpr float ULDUAR_ALGALON_KITE_MIN_OFFSET = 7.8f;
inline constexpr float ULDUAR_ALGALON_KITE_STAGE_OFFSET = 11.0f;
inline constexpr uint32 ULDUAR_ALGALON_KITE_WAIT_MS = 6000;
inline constexpr uint32 ULDUAR_ALGALON_KITE_RETRY_MS = 3000;
inline constexpr uint32 ULDUAR_ALGALON_KITE_STALL_MS = 12000;
inline constexpr float ULDUAR_ALGALON_KITE_BESIDE = 5.0f;
inline constexpr float ULDUAR_ALGALON_CONSTELLATION_EAT_RADIUS = 6.5f;
inline constexpr float ULDUAR_ALGALON_CONSTELLATION_LOW_Z = 7.5f;
inline constexpr float ULDUAR_ALGALON_KITE_SWING = static_cast<float>(M_PI) / 6.0f;
inline constexpr float ULDUAR_ALGALON_TAUNT_REACH = 28.0f;
inline constexpr float ULDUAR_ALGALON_TAUNT_SPOT_NEAR = 12.0f;
inline constexpr float ULDUAR_ALGALON_TAUNT_SPOT_FAR = 20.0f;
inline constexpr float ULDUAR_ALGALON_TAUNT_LINE_SLACK = 0.5f;
inline constexpr float ULDUAR_ALGALON_HANDLER_HOLE_CLEARANCE = 12.0f;
inline constexpr float ULDUAR_ALGALON_HANDLER_KEEP_MARGIN = 2.0f;
inline constexpr uint32 ULDUAR_ALGALON_TAUNT_COOLDOWN_MS = 8000;
inline constexpr uint32 ULDUAR_ALGALON_OFFTANK_TAUNT_SECONDS = 30;
inline constexpr float ULDUAR_ALGALON_TANK_SHELTER_REACH = 35.0f;
inline constexpr float ULDUAR_ALGALON_PAIR_STAR_KEEP_REACH = 43.0f;
inline constexpr uint32 ULDUAR_ALGALON_PAIR_STAR_DUE_SECONDS = 45;
inline constexpr float ULDUAR_ALGALON_ROOM_CLAMP = 44.0f;

inline constexpr uint8 ULDUAR_ALGALON_PHASE_PUNCH_SWAP_STACKS = 4;
inline constexpr uint8 ULDUAR_ALGALON_EARLY_SWAP_STACKS = 3;
inline constexpr uint8 ULDUAR_ALGALON_EARLY_SWAP_PARTNER_STACKS = 1;
inline constexpr uint32 ULDUAR_ALGALON_EARLY_SWAP_SECONDS = 15;
inline constexpr uint8 ULDUAR_ALGALON_HANDOVER_PARTNER_STACKS = 2;

inline constexpr uint32 ULDUAR_ALGALON_PHASE_PUNCH_INTERVAL_MS = 15500;
inline constexpr uint32 ULDUAR_ALGALON_BERSERK_MS = 360000;
inline constexpr int32 ULDUAR_ALGALON_BERSERK_BIG_BANG_MS = 5000;
inline constexpr int32 ULDUAR_ALGALON_TAUNTS_HELD_MS = 18000;
inline constexpr int32 ULDUAR_ALGALON_SHIELD_KEPT_MS = 30000;
inline constexpr int32 ULDUAR_ALGALON_BERSERK_SHIELD_LEAD_MS = 2250;
inline constexpr int32 ULDUAR_ALGALON_BERSERK_STAND_BY_MS = 1500;
inline constexpr int32 ULDUAR_ALGALON_BERSERK_TAUNT_LEAD_MS = 250;
inline constexpr int32 ULDUAR_ALGALON_BERSERK_SHIELD_MIN_MS = 500;
inline constexpr int32 ULDUAR_ALGALON_PUNCH_SLACK_MS = 300;
inline constexpr int32 ULDUAR_ALGALON_PUNCH_WAIT_MS = 750;
inline constexpr int32 ULDUAR_ALGALON_PUNCH_HOLD_MS = 2000;

inline constexpr uint32 ULDUAR_ALGALON_FIRST_BIG_BANG_MS = 90000;
inline constexpr uint32 ULDUAR_ALGALON_BIG_BANG_INTERVAL_MS = 90500;
inline constexpr int32 ULDUAR_ALGALON_BIG_BANG_CAST_MS = 8000;
inline constexpr uint32 ULDUAR_ALGALON_SHELTER_WINDOW_SECONDS = 30;
inline constexpr uint32 ULDUAR_ALGALON_KITE_RESERVE_SECONDS = 60;
inline constexpr uint8 ULDUAR_ALGALON_KITE_RESERVED_HOLES = 2;
inline constexpr uint32 ULDUAR_ALGALON_COOLDOWN_HOLD_SECONDS = 20;
inline constexpr uint32 ULDUAR_ALGALON_GATHER_LEAD_SECONDS = 10;
inline constexpr int32 ULDUAR_ALGALON_HIDE_MARGIN_MS = 2500;
inline constexpr int32 ULDUAR_ALGALON_HIDE_CAST_SLACK_MS = 250;
inline constexpr int32 ULDUAR_ALGALON_HIDE_KEEP_MS = 1250;
inline constexpr float ULDUAR_ALGALON_NITRO_MIN_WALK = 10.0f;
inline constexpr int32 ULDUAR_ALGALON_SOAK_DEFENSIVE_MS = 3000;
inline constexpr int32 ULDUAR_ALGALON_SOAK_DISPERSION_MS = 5400;
inline constexpr int32 ULDUAR_ALGALON_EXTERNAL_MIN_REMAINING_MS = 4000;
inline constexpr uint32 ULDUAR_ALGALON_RESCUE_WINDOW_MS = 4000;
inline constexpr float ULDUAR_ALGALON_RESCUE_HP_PCT = 60.0f;
inline constexpr float ULDUAR_ALGALON_RESCUE_LAY_ON_HANDS_PCT = 30.0f;
inline constexpr int32 ULDUAR_ALGALON_PREP_GCD_MS = 1500;
inline constexpr int32 ULDUAR_ALGALON_LAST_IN_MARGIN_MS = 1500;
inline constexpr int32 ULDUAR_ALGALON_HOLD_LEAVE_LEAD_MS = 500;
inline constexpr uint32 ULDUAR_ALGALON_BIG_BANG_STILL_MS = 3000;
inline constexpr float ULDUAR_ALGALON_TANK_DEFENSIVE_PCT = 60.0f;
inline constexpr float ULDUAR_ALGALON_TANK_LAY_ON_HANDS_PCT = 25.0f;
inline constexpr uint32 ULDUAR_ALGALON_TANK_WINDOW_LEAD_MS = 1000;
inline constexpr float ULDUAR_ALGALON_TANK_WINDOW_PCT = 80.0f;
inline constexpr uint32 ULDUAR_ALGALON_TANK_WINDOW_TAIL_MS = 5000;
inline constexpr uint32 ULDUAR_ALGALON_TANK_DEFENSIVE_CLAIM_MS = 1000;
inline constexpr float ULDUAR_ALGALON_SACRIFICE_MIN_PCT = 50.0f;
inline constexpr float ULDUAR_ALGALON_EXPLOSION_LOW_PCT = 3.0f;
inline constexpr uint32 ULDUAR_ALGALON_EXPLOSION_COVER_LEAD_MS = 3500;
inline constexpr float ULDUAR_ALGALON_EXPLOSION_COVER_HP_PCT = 5.0f;
inline constexpr uint32 ULDUAR_ALGALON_EXPLOSION_COVER_MS = 6000;
inline constexpr uint32 ULDUAR_ALGALON_EXPLOSION_COVER_MIN_UNDER = 2;
inline constexpr uint32 ULDUAR_ALGALON_EXPLOSION_PERSONAL_LEAD_MS = 1500;
inline constexpr float ULDUAR_ALGALON_COVERED_EXPLOSION_FACTOR = 0.8f;
inline constexpr uint32 ULDUAR_ALGALON_EXPLOSION_STACK_MS = 3000;
inline constexpr uint32 ULDUAR_ALGALON_EXPLOSION_STACK_MAX = 3;
inline constexpr uint32 ULDUAR_ALGALON_EXPLOSION_CONSUMABLE_HEAL = 3500;
inline constexpr float ULDUAR_ALGALON_BUTTON_HOLD_PCT = 35.0f;
inline constexpr uint32 ULDUAR_ALGALON_HEALER_FIRST_LEAD_MS = 6000;
inline constexpr uint32 ULDUAR_ALGALON_HEAL_IN_FLIGHT = 6000;
inline constexpr float ULDUAR_ALGALON_HEAL_SPLASH_RADIUS = 12.0f;
inline constexpr int32 ULDUAR_ALGALON_HEAL_SPLASH_MIN = 2;
inline constexpr float ULDUAR_ALGALON_AURA_RANGE = 40.0f;
inline constexpr uint8 ULDUAR_ALGALON_TANK_HEALERS_10 = 1;
inline constexpr uint8 ULDUAR_ALGALON_TANK_HEALERS_25 = 2;
inline constexpr float ULDUAR_ALGALON_TANK_CRITICAL_PCT = 50.0f;
inline constexpr float ULDUAR_ALGALON_HOLDER_URGENT_PCT = 70.0f;
inline constexpr float ULDUAR_ALGALON_TANK_HEALER_SELF_PCT = 50.0f;
inline constexpr float ULDUAR_ALGALON_HOLDER_TOPOFF_PCT = 95.0f;
inline constexpr float ULDUAR_ALGALON_OFFTANK_TOPOFF_PCT = 85.0f;
inline constexpr float ULDUAR_ALGALON_OFFTANK_MARGIN_PCT = 15.0f;
inline constexpr float ULDUAR_ALGALON_RUN_SPEED = 7.0f;
inline constexpr float ULDUAR_ALGALON_FAR_HOLE_YARDS = 35.0f;
inline constexpr float ULDUAR_ALGALON_NEAR_HOLE_STANDOFF = 30.0f;
inline constexpr uint32 ULDUAR_ALGALON_FAR_HOLE_SECONDS = 15;
inline constexpr int32 ULDUAR_ALGALON_MELEE_FAR_HOLE_MARGIN_MS = 3000;
inline constexpr float ULDUAR_ALGALON_REBIRTH_REACH = 27.0f;
inline constexpr float ULDUAR_ALGALON_REBIRTH_STANDOFF = 25.0f;
inline constexpr uint32 ULDUAR_ALGALON_REBIRTH_CLEAR_SECONDS = 18;

inline constexpr int32 ULDUAR_ALGALON_UNDER_LEAD_MS = 4000;
inline constexpr int32 ULDUAR_ALGALON_UNDER_TAIL_MS = 600;
inline constexpr int32 ULDUAR_ALGALON_PHASE_STRIP_MS = 1000;
inline constexpr int32 ULDUAR_ALGALON_UNDER_HIDE_EXTRA_MS = 3000;
inline constexpr int32 ULDUAR_ALGALON_UNDER_HIDE_STRETCH_MS = 4000;
inline constexpr int32 ULDUAR_ALGALON_UNDER_DEATH_LEAD_MS = 1500;
inline constexpr int32 ULDUAR_ALGALON_UNDER_FINISH_MS = 5000;
inline constexpr int32 ULDUAR_ALGALON_UNDER_RELEASE_FROM_MS = 15000;
inline constexpr int32 ULDUAR_ALGALON_UNDER_RELEASE_TO_MS = 8000;
inline constexpr uint32 ULDUAR_ALGALON_UNDER_LATE_HOLD_MS = 1000;
inline constexpr uint32 ULDUAR_ALGALON_UNDER_SOAKER_GRACE_MS = 2000;
inline constexpr uint32 ULDUAR_ALGALON_UNDER_KEEP_MS = 1200;
inline constexpr int32 ULDUAR_ALGALON_UNDER_DYING_MS = 3000;
inline constexpr float ULDUAR_ALGALON_UNDER_TEAM_PCT_PER_SEC = 6.0f;
inline constexpr int32 ULDUAR_ALGALON_UNDER_SWITCH_MS = 3000;
inline constexpr int32 ULDUAR_ALGALON_UNDER_BULK_SLACK_MS = 35000;
inline constexpr uint32 ULDUAR_ALGALON_UNDER_FINISH_TICKS = 5;
inline constexpr int32 ULDUAR_ALGALON_UNDER_FINISH_HELP_MS = 15000;
inline constexpr uint32 ULDUAR_ALGALON_UNDER_FINISH_HELP_BIG_BANG = 2;
inline constexpr float ULDUAR_ALGALON_UNDER_FINISH_REACH = 31.0f;
inline constexpr float ULDUAR_ALGALON_UNDER_FINISHER_PCT_PER_SEC = 1.0f;
inline constexpr float ULDUAR_ALGALON_UNDER_HOLE_REACH = 22.0f;

inline constexpr int32 ULDUAR_ALGALON_STAR_PACING_GAP_MS = 8000;
inline constexpr uint32 ULDUAR_ALGALON_STAR_EXPLOSION_MAX_10 = 16913;
inline constexpr uint32 ULDUAR_ALGALON_STAR_EXPLOSION_MAX_25 = 21526;
inline constexpr int32 ULDUAR_ALGALON_STAR_SERIAL_SECONDS = 16;
inline constexpr float ULDUAR_ALGALON_STAR_CLEAR_RADIUS = 7.0f;
inline constexpr float ULDUAR_ALGALON_STAR_TANK_CLEARANCE = 9.0f;
inline constexpr float ULDUAR_ALGALON_STAR_BOSS_CLEARANCE = 16.0f;
inline constexpr float ULDUAR_ALGALON_STAR_DYING_HP_PCT = 5.0f;
inline constexpr float ULDUAR_ALGALON_STAR_DYING_RADIUS = 8.0f;
inline constexpr float ULDUAR_ALGALON_STAR_DYING_HOLD_RADIUS = 12.0f;
inline constexpr float ULDUAR_ALGALON_STAR_TEAM_REACH = 28.0f;
inline constexpr float ULDUAR_ALGALON_STAR_TEAM_STANDOFF = 25.0f;
inline constexpr float ULDUAR_ALGALON_STAR_TEAM_HOLD_MIN = 12.0f;
inline constexpr uint8 ULDUAR_ALGALON_STAR_TEAM_10 = 2;
inline constexpr uint8 ULDUAR_ALGALON_STAR_TEAM_25 = 3;
inline constexpr uint8 ULDUAR_ALGALON_STAR_TEAM_EXTRA_25 = 2;
inline constexpr uint32 ULDUAR_ALGALON_STAR_TEAM_EXTRA_BIG_BANG = 2;
inline constexpr uint32 ULDUAR_ALGALON_STAR_LEFTOVER_BIG_BANG = 2;
inline constexpr int32 ULDUAR_ALGALON_STAR_LEFTOVER_HOLD_MS = 2000;
inline constexpr float ULDUAR_ALGALON_SPLASH_RADIUS = 15.0f;
inline constexpr float ULDUAR_ALGALON_SPLASH_PAST_REACH = 11.0f;
inline constexpr float ULDUAR_ALGALON_GROUND_SPLASH_RADIUS = 25.0f;
inline constexpr float ULDUAR_ALGALON_BEAR_CLEAVE_RADIUS = 12.0f;

inline constexpr uint32 ULDUAR_ALGALON_STAR_LOG_MS = 4000;
inline constexpr uint32 ULDUAR_ALGALON_STAR_LOG_STEP_MS = 500;
inline constexpr uint32 ULDUAR_ALGALON_STAR_LOG_MIN_MS = 2000;
inline constexpr float ULDUAR_ALGALON_STAR_DRAIN_PCT_PER_SEC = 1.0f;
inline constexpr float ULDUAR_ALGALON_STAR_DROPPED_PCT_PER_SEC = 5.0f;
inline constexpr int32 ULDUAR_ALGALON_STAR_DROP_CARRY_MS = 4000;
inline constexpr int32 ULDUAR_ALGALON_STAR_KILL_START_MS = 2000;
inline constexpr float ULDUAR_ALGALON_STAR_KILL_SLOW_PCT_PER_SEC = 5.5f;
inline constexpr float ULDUAR_ALGALON_STAR_KILL_FAST_PCT_PER_SEC = 9.0f;
inline constexpr float ULDUAR_ALGALON_STAR_KILL_MEASURED_PCT_PER_SEC = 3.5f;
inline constexpr float ULDUAR_ALGALON_STAR_KILL_PEAK_PCT_PER_SEC = 12.0f;
inline constexpr int32 ULDUAR_ALGALON_STAR_DUE_HORIZON_MS = 30000;
inline constexpr int32 ULDUAR_ALGALON_STAR_KEEP_GAP_MS = 6000;
inline constexpr int32 ULDUAR_ALGALON_STAR_BIG_BANG_LEAD_MS = 1000;
inline constexpr int32 ULDUAR_ALGALON_STAR_BIG_BANG_TAIL_MS = 3000;
inline constexpr int32 ULDUAR_ALGALON_STAR_VOID_RECOVERY_MS = 16000;
inline constexpr int32 ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_MS = 4800;
inline constexpr int32 ULDUAR_ALGALON_STAR_IMPACT_LEAD_MS = 4000;
inline constexpr int32 ULDUAR_ALGALON_STAR_IMPACT_TAIL_MS = 5000;
inline constexpr int32 ULDUAR_ALGALON_STAR_SMASH_RECOVERY_MS = 10000;
inline constexpr uint32 ULDUAR_ALGALON_FIRST_SMASH_IMPACT_MS = 30900;
inline constexpr int32 ULDUAR_ALGALON_COSMIC_SMASH_INTERVAL_MS = 25500;
inline constexpr uint8 ULDUAR_ALGALON_SMASH_FORECAST = 3;
inline constexpr uint32 ULDUAR_ALGALON_STAR_DYING_MS = 4000;

inline constexpr float ULDUAR_ALGALON_COSMIC_SMASH_TRIGGER_RADIUS = 15.0f;
inline constexpr float ULDUAR_ALGALON_COSMIC_SMASH_CLEARANCE = 15.0f;
inline constexpr float ULDUAR_ALGALON_COSMIC_SMASH_MIN_CLEARANCE = 10.0f;
inline constexpr int32 ULDUAR_ALGALON_COSMIC_SMASH_IMPACT_SPREAD_MS = 300;
inline constexpr float ULDUAR_ALGALON_SMASH_DETOUR_RADIUS = 12.0f;
inline constexpr int32 ULDUAR_ALGALON_SMASH_IN_LEAD_MS = 500;
inline constexpr float ULDUAR_ALGALON_COSMIC_SMASH_HOLD_RADIUS = 19.0f;
inline constexpr float ULDUAR_ALGALON_DODGE_SEARCH_RADIUS = 24.0f;
inline constexpr int32 ULDUAR_ALGALON_MARKER_LIFETIME_MS = 5500;
inline constexpr float ULDUAR_ALGALON_SWEEP_STEP = 2.0f;
inline constexpr float ULDUAR_ALGALON_SWEEP_ANGLE_STEP = static_cast<float>(M_PI) / 8.0f;
inline constexpr uint8 ULDUAR_ALGALON_SWEEP_BEARINGS = 16;
inline constexpr float ULDUAR_ALGALON_AREA_TAUNT_RANGE = 10.0f;

inline constexpr uint8 ULDUAR_ALGALON_HEALER_SLOTS = 4;
inline constexpr uint8 ULDUAR_ALGALON_RANGED_INNER_SLOTS = 6;
inline constexpr uint8 ULDUAR_ALGALON_RANGED_OUTER_SLOTS = 8;
inline constexpr uint8 ULDUAR_ALGALON_TOTAL_SLOTS =
    ULDUAR_ALGALON_HEALER_SLOTS + ULDUAR_ALGALON_RANGED_INNER_SLOTS + ULDUAR_ALGALON_RANGED_OUTER_SLOTS;
inline constexpr float ULDUAR_ALGALON_SLOT_TOLERANCE = 2.0f;
inline constexpr float ULDUAR_ALGALON_CAST_REACH_INSET = 1.0f;
inline constexpr float ULDUAR_ALGALON_FORMATION_CLEARANCE = 13.5f;
inline constexpr float ULDUAR_ALGALON_HOLDER_ON_SPOT_RADIUS = 3.0f;
inline constexpr float ULDUAR_ALGALON_OFFTANK_STEP = 7.0f;
inline constexpr uint8 ULDUAR_ALGALON_MELEE_STAGE_SPOTS = 10;
inline constexpr uint32 ULDUAR_ALGALON_MELEE_RELEASE_MS = 8000;
inline constexpr uint32 ULDUAR_ALGALON_MELEE_RELEASE_ANYWAY_MS = 20000;
inline constexpr float ULDUAR_ALGALON_MELEE_SPOT_INSET = 3.0f;
inline constexpr uint32 ULDUAR_ALGALON_OPENER_MS = 20000;
inline constexpr float ULDUAR_ALGALON_TRICKS_RANGE = 20.0f;
inline constexpr float ULDUAR_ALGALON_MISDIRECTION_RANGE = 100.0f;
inline constexpr uint32 ULDUAR_ALGALON_PULL_HOLD_MS = 3000;
inline constexpr uint32 ULDUAR_ALGALON_TANK_CALL_MS = 5000;
inline constexpr uint32 ULDUAR_ALGALON_UNREACH_GRACE_MS = 500;
inline constexpr float ULDUAR_ALGALON_UNREACH_STEP = 15.5f;
inline constexpr int32 ULDUAR_ALGALON_HIDE_CALL_MS = 3000;
inline constexpr int32 ULDUAR_ALGALON_HUMAN_SOAK_CALL_MS = 4000;
inline constexpr float ULDUAR_ALGALON_SLOT_DISPLACE_RADIUS = 12.0f;

inline constexpr uint32 ULDUAR_ALGALON_STATE_TICK_MS = 250;
inline constexpr uint32 ULDUAR_ALGALON_STATE_STALE_MS = 1000;
inline constexpr uint32 ULDUAR_ALGALON_STALL_MS = 500;

extern const Position ULDUAR_ALGALON_ROOM_CENTER;
extern const Position ULDUAR_ALGALON_PICKUP_SLOT;
extern const Position ULDUAR_ALGALON_PULL_OFFTANK_SLOT;
extern const Position ULDUAR_ALGALON_TANK_SLOT;
extern const Position ULDUAR_ALGALON_HOLD_SPOT;
extern const Position ULDUAR_ALGALON_OFFTANK_SLOT;
extern const std::array<Position, ULDUAR_ALGALON_TOTAL_SLOTS> ULDUAR_ALGALON_RING_SLOTS;
extern const std::array<Position, ULDUAR_ALGALON_MELEE_STAGE_SPOTS> ULDUAR_ALGALON_MELEE_STAGE_SLOTS;

inline bool AnyMember(Player* member) { return member; }
bool InFight(Player* member);
bool CanStayOut(Player* member);
bool IsBot(Player* member);

template <bool (*Keep)(Player*)>
class GroupMembers
{
public:
    using value_type = Player*;

    class Iterator
    {
    public:
        explicit Iterator(GroupReference* ref) : _ref(ref) { Skip(); }
        Player* operator*() const { return _ref->GetSource(); }
        bool operator!=(Iterator const& other) const { return _ref != other._ref; }
        Iterator& operator++()
        {
            _ref = _ref->next();
            Skip();
            return *this;
        }

    private:
        void Skip()
        {
            while (_ref && !Keep(_ref->GetSource()))
                _ref = _ref->next();
        }

        GroupReference* _ref;
    };

    explicit GroupMembers(Group* group) : _first(group ? group->GetFirstMember() : nullptr) {}
    Iterator begin() const { return Iterator(_first); }
    Iterator end() const { return Iterator(nullptr); }

private:
    GroupReference* _first;
};

using Members = GroupMembers<&AnyMember>;
using Fighters = GroupMembers<&InFight>;
using Unphased = GroupMembers<&CanStayOut>;
using Bots = GroupMembers<&IsBot>;

inline constexpr auto Always = [](auto const&) { return true; };
inline constexpr auto ByGuid = [](Unit const* unit) { return unit->GetGUID(); };

template <class Units, class Price, class Allowed>
typename Units::value_type const* Cheapest(Units const& units, Price const& price, Allowed const& allowed)
{
    typename Units::value_type const* pick = nullptr;
    std::optional<decltype(price(*units.begin()))> lowest;
    for (auto const& unit : units)
    {
        auto const cost = price(unit);
        if ((lowest && !(cost < *lowest)) || !allowed(unit))
            continue;

        pick = &unit;
        lowest = cost;
    }

    return pick;
}

template <class Units, class Key>
void SortBy(Units& units, Key const& key)
{
    std::sort(units.begin(), units.end(), [&key](auto const& a, auto const& b) { return key(a) < key(b); });
}

using Ring = std::array<Position, ULDUAR_ALGALON_SWEEP_BEARINGS>;
Position SpotAt(Position const& from, float angle, float yards, float z = ULDUAR_ALGALON_FLOOR_Z);
Ring RingAround(Position const& center, float radius, float z = ULDUAR_ALGALON_FLOOR_Z);

Creature* FindAlgalon(Player* bot);
Spell* CurrentBigBang(Unit* boss);
Creature* EngagedAlgalon(Player* bot);
ObjectGuid GuidOf(Unit const* unit);
ObjectGuid GuidOf(AlgalonScanUnit const* unit);
Player* FindGroupMember(Group* group, ObjectGuid const& guid);
ObjectGuid StarFocusOf(AlgalonEncounterState const& state, ObjectGuid const& member);
float NearestRaidMember(Group* group, Position const& spot);
float SegmentDistance(Position const& from, Position const& to, Position const& point);
bool BigBangDueWithin(AlgalonEncounterState const& state, uint32 seconds, uint32 now);
bool BossStillAfterBigBang(AlgalonEncounterState const& state, uint32 now);
uint8 ReservedHoles(AlgalonEncounterState const& state, uint32 now);
AlgalonScanUnit const* FindScanned(std::vector<AlgalonScanUnit> const& units, ObjectGuid const& guid);
Creature* Resolve(Player* bot, ObjectGuid const& guid);
bool IsKiteHole(AlgalonEncounterState const& state, AlgalonScanUnit const& hole);
bool PairHoleUp(AlgalonEncounterState const& state);
bool OnlyHoleWithin(AlgalonEncounterState const& state, AlgalonScanUnit const& hole, Position const& from,
                    float reach);
bool IsOwnHole(AlgalonEncounterState const& state, AlgalonScanUnit const& hole,
               ObjectGuid const& except = ObjectGuid::Empty);
AlgalonScanUnit const* NearestShelter(AlgalonEncounterState const& state, Position const& from);
int32 RunMs(Unit* unit, float yards);
float YardsToShelter(Position const& from, Position const& hole);
bool ShelterInReach(Player* bot, AlgalonEncounterState const& state, AlgalonScanUnit const& hole);
AlgalonScanUnit const* ShelterHole(Player* bot, AlgalonEncounterState const& state);
Player* FindTracker(Group* group);
std::vector<Player*> PairTanks(Group* group, AlgalonEncounterState const& state);
Player* PairPartner(Group* group, AlgalonEncounterState const& state, Player* tank);
void SendAlgalonCall(Player* sender, std::string const& text);
Player* BossHolder(Unit* boss);
AlgalonScanUnit const* UrgentStar(AlgalonEncounterState const& state);
int32 MsUntil(uint32 when, uint32 now);
int32 DrainDeathMs(AlgalonScanUnit const& star);
int32 StarDeathAt(AlgalonScanUnit const& star, float lossPctPerSec);
uint32 ExplosionMax(Unit const* member);
Position ClampIntoRoom(Position const& spot);
bool StarDying(AlgalonScanUnit const& star);
bool DyingStarNear(AlgalonEncounterState const& state, Position const& spot, float radius);
bool ClearOfHoles(AlgalonEncounterState const& state, Position const& spot);
bool ClearOfMarkers(AlgalonEncounterState const& state, Position const& spot);
AlgalonScanUnit const* HoleAcrossPath(AlgalonEncounterState const& state, Position const& from, Position const& to,
                                      bool phased, float clearance = ULDUAR_ALGALON_HOLE_PATH_CLEARANCE);
bool FindHoleDetour(Player* bot, AlgalonEncounterState const& state, AlgalonScanUnit const& hole, Position const& to,
                    Position& waypoint);
uint32 SpellIdOf(Player* player, char const* spell);
bool CanPay(Player* caster, SpellInfo const* info);
uint32 ExternalSpell(Player* provider, char const* spell, bool phasedToo = false);
bool ExternalReaches(Player* provider, uint32 spellId, Player* target);
bool CastOn(Player* bot, char const* spell, Unit* target);
void StopCasting(Player* bot, bool channelsToo = false);
LastMovement& Booking(Player* bot);
bool ReleaseStalledWalk(Player* bot);
void DropForeignBooking(Player* bot, Position const& own, MovementPriority upTo);

template <class Kept>
RaidWalkAction::Walk Keeping(bool (*walk)(RaidWalkAction&, Player*, Kept&))
{
    return [walk, kept = Kept()](RaidWalkAction& self, Player* bot) mutable { return walk(self, bot, kept); };
}

bool AlgalonInRoom(Player* bot);
bool AlgalonPresent(Player* bot);
bool AlgalonEngaged(Player* bot);
bool AlgalonInPhaseOne(Player* bot);
bool IsAlgalonPhased(Unit const* unit);
bool AlgalonBigBangCasting(Player* bot);
int32 AlgalonBigBangRemainingMs(Player* bot);
bool AlgalonBigBangWithin(Player* bot, uint32 seconds);
bool AlgalonBigBangLatched(Player* bot);
bool AlgalonPhaseStripPending(Player* bot);
int32 AlgalonMsToBigBangHit(Player* bot);
bool AlgalonHoldsConstellation(Player* bot);
bool AlgalonHoleNear(Player* bot, float radius);
Player* GetAlgalonBossTank(Player* bot);
bool IsAlgalonSwapTank(Player* player);
uint8 GetAlgalonPhasePunchStacks(Player* player);
bool AlgalonSpotInRoom(Position const& spot);
}

#endif
