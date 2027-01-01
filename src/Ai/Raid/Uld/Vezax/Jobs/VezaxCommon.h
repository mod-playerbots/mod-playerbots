/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXCOMMON_H
#define PLAYERBOTS_ULDVEZAXCOMMON_H

#include "Define.h"
#include "Position.h"
#include "RaidFight.h"
#include "RaidRows.h"
#include "UldData.h"
#include <optional>
#include <string>

class SpellInfo;

namespace UldVezax
{
using namespace RaidRows;

enum UlduarVezaxIds
{
    SPELL_MARK_OF_THE_FACELESS = 63276,
    SPELL_VEZAX_SHADOW_CRASH_CAST = 62660,
    SPELL_VEZAX_SHADOW_CRASH_FIELD = 63277,
    SPELL_VEZAX_SEARING_FLAMES = 62661,
    SPELL_VEZAX_SURGE_OF_DARKNESS = 62662,
    SPELL_VEZAX_SARONITE_BARRIER = 63364,
    SPELL_VEZAX_SARONITE_VAPORS_AURA = 63323,
    SPELL_VEZAX_SUMMON_SARONITE_ANIMUS = 63145,
    SPELL_VEZAX_SUMMON_SARONITE_VAPORS = 63081,
    SPELL_VEZAX_PROFOUND_DARKNESS = 63420,
    SPELL_VEZAX_PAIN_SUPPRESSION = 33206,
    SPELL_VEZAX_GUARDIAN_SPIRIT = 47788,

    NPC_VEZAX = 33271,
    NPC_VEZAX_SARONITE_ANIMUS = 33524,
    NPC_VEZAX_SARONITE_VAPORS = 33488,
};

inline constexpr float ULDUAR_VEZAX_SHADOW_CRASH_IMPACT_RADIUS = 10.0f;
inline constexpr float ULDUAR_VEZAX_SHADOW_CRASH_WALK_CLEARANCE = 11.0f;
inline constexpr float ULDUAR_VEZAX_SHADOW_CRASH_DODGE_CLEARANCE = 12.0f;
inline constexpr float ULDUAR_VEZAX_SHADOW_CRASH_DODGE_SEARCH_RADIUS = 25.0f;
inline constexpr uint32 ULDUAR_VEZAX_SHADOW_CRASH_LAND_SLACK_MS = 500;
inline constexpr uint32 ULDUAR_VEZAX_WALK_STALL_MS = 500;
inline constexpr uint8 ULDUAR_VEZAX_LATE_SURGE = 2;

inline constexpr uint32 ULDUAR_VEZAX_VAPOR_INTERVAL_MS = 30000;
inline constexpr uint8 ULDUAR_VEZAX_ANIMUS_VAPORS = 6;
inline constexpr uint32 ULDUAR_VEZAX_ANIMUS_AFTER_VAPOR_MS = 8000;
inline constexpr uint32 ULDUAR_VEZAX_BURST_ANIMUS_GRACE_MS = 5000;

inline constexpr uint32 ULDUAR_VEZAX_ANIMUS_TANK_LEAD_MS = 6000;
inline constexpr uint32 ULDUAR_VEZAX_ANIMUS_LUST_LEAD_MS = 5000;
inline constexpr uint32 ULDUAR_VEZAX_ANIMUS_HOLD_CAP_MS = 10000;
inline constexpr uint32 ULDUAR_VEZAX_ANIMUS_REDIRECT_MS = 6000;
inline constexpr uint8 ULDUAR_VEZAX_REDIRECT_SAVE_SUMMON = 5;
inline constexpr float ULDUAR_VEZAX_TRICKS_RANGE = 20.0f;
inline constexpr float ULDUAR_VEZAX_THREAT_SHARE = 0.9f;
inline constexpr float ULDUAR_VEZAX_VAPOR_AREA_CLEARANCE = 15.0f;
inline constexpr float ULDUAR_VEZAX_HOLD_HEALTH_PCT = 10.0f;
inline constexpr float ULDUAR_VEZAX_TANK_HOLD_HEALTH_PCT = 2.0f;
inline constexpr float ULDUAR_VEZAX_ANIMUS_BRING_BACK_RADIUS = 3.0f;
inline constexpr float ULDUAR_VEZAX_SHADOW_CRASH_MIN_RANGE = 3.0f;
inline constexpr float ULDUAR_VEZAX_ANIMUS_MELEE_MARGIN = 2.0f;
inline constexpr float ULDUAR_VEZAX_ANIMUS_MELEE_SPREAD = 2.0f;
inline constexpr uint8 ULDUAR_VEZAX_ANIMUS_MELEE_LANES = 5;

inline constexpr float ULDUAR_VEZAX_HAZARD_RADIUS = 8.0f;
inline constexpr float ULDUAR_VEZAX_HAZARD_LOCAL_SEARCH_RADIUS = 25.0f;
inline constexpr float ULDUAR_VEZAX_SHADOW_CRASH_SOAK_MAX_TRAVEL = 20.0f;
inline constexpr float ULDUAR_VEZAX_SHADOW_CRASH_SOAK_RADIUS = ULDUAR_VEZAX_HAZARD_RADIUS - 1.0f;

inline constexpr float ULDUAR_VEZAX_ARC_ORIENTATION = 1.5708f;

inline constexpr float ULDUAR_VEZAX_CAMP_RADIUS = 35.0f;
inline constexpr float ULDUAR_VEZAX_CAMP_ROW_SPACING = 2.25f;
inline constexpr float ULDUAR_VEZAX_CAMP_FILE_SPACING = 3.0f;
inline constexpr float ULDUAR_VEZAX_CAMP_GROUP_OFFSET = 4.0f;
inline constexpr float ULDUAR_VEZAX_CAMP_STRAFE = 15.0f;
inline constexpr uint8 ULDUAR_VEZAX_CAMP_ROWS = 5;
inline constexpr uint8 ULDUAR_VEZAX_CAMP_FILES = 2;

inline constexpr uint8 ULDUAR_VEZAX_GROUP_SLOTS = ULDUAR_VEZAX_CAMP_ROWS * ULDUAR_VEZAX_CAMP_FILES;
inline constexpr uint8 ULDUAR_VEZAX_TOTAL_SLOTS = 2 * ULDUAR_VEZAX_GROUP_SLOTS;

inline constexpr float ULDUAR_VEZAX_SLOT_TOLERANCE = 1.2f;
inline constexpr float ULDUAR_VEZAX_TANK_SLOT_TOLERANCE = 3.0f;

inline constexpr float ULDUAR_VEZAX_FACING_ARC_DEG = 36.0f;

inline constexpr float ULDUAR_VEZAX_ARENA_RADIUS = 45.0f;
inline constexpr float ULDUAR_VEZAX_ARENA_HEIGHT = 10.0f;

inline constexpr float ULDUAR_VEZAX_FLOOR_STEP = 5.0f;
inline constexpr float ULDUAR_VEZAX_FLOOR_CLIP = 1.0f;

inline constexpr float ULDUAR_VEZAX_MARK_LEECH_RADIUS = 15.0f;
inline constexpr float ULDUAR_VEZAX_MARK_BREAK_DISTANCE = 18.0f;
inline constexpr float ULDUAR_VEZAX_MARK_SIDE_OFFSET = 40.0f;
inline constexpr float ULDUAR_VEZAX_MARK_SPOT_RADIUS = 26.0f;
inline constexpr float ULDUAR_VEZAX_MARK_SPOT_ARC_OFFSET = 2.3208f;
inline constexpr float ULDUAR_VEZAX_MARK_SPOT_TOLERANCE = 3.0f;

extern const Position ULDUAR_VEZAX_ANCHOR;

struct VezaxView
{
    Unit* vezax = nullptr;
    bool engaged = false;
    bool tank = false;
    bool mainTank = false;
    bool heal = false;
    bool ranged = false;
};

enum class Floor : uint8
{
    On,
    Edge,
    Off
};

VezaxView const& ViewOf(Player* bot);
void ForgetView(Player* bot);
bool HardMode(Player* bot);
Unit* AnimusTarget(Player* bot);

Position SpotAt(Position const& from, float bearing, float yards);
Floor CheckFloor(Player* bot, Position const& from, Position& point);
bool PutOnFloor(Player* bot, Position& point);
bool WalkNears(Player* bot, Position const& destination, Position const& point, float berth);
std::optional<Position> SpotClearOf(Player* bot, Position const& centre, float berth, float farthest);
bool GoTo(RaidWalkAction& walker, Player* bot, Position const& spot,
          MovementPriority priority = MovementPriority::MOVEMENT_FORCED);
void ReleaseOtherWalk(RaidWalkAction& walker, Position const& spot);

SpellInfo const* SpellNamed(Player* bot, std::string const& spell);
bool SpellInReach(Player* bot, char const* spell, Unit* target);
}

#endif
