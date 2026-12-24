/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONCOMMON_H
#define _PLAYERBOT_SARTHARIONCOMMON_H

#include "OSData.h"
#include "OSShared.h"
#include "Position.h"

#include <vector>

class Player;
class PlayerbotAI;
class Unit;
class WorldObject;

namespace OsSartharion
{
using namespace ObsidianSanctum;

inline constexpr uint32 OS_BOSS_SARTHARION = OS_DATA_SARTHARION;

enum class TsunamiWave : uint8
{
    None,
    Left,
    Right
};

enum class CorridorGroup : uint8
{
    Tank,
    Melee,
    Raid
};

extern Position const SAFE_AREA_SOUTH;
extern Position const SAFE_AREA_NORTH;
extern Position const TENEBRON_LANDING;
extern Position const SHADRON_LANDING;
extern Position const VESPERON_LANDING;

extern Position const TENEBRON_TANK_SPOT;
extern Position const SHADRON_TANK_SPOT;
extern Position const VESPERON_TANK_SPOT;
extern Position const SHADRON_PICKUP_SPOT;
extern Position const OFFTANK_IDLE_SPOT;

inline constexpr float TANK_HOLD_LEFT_X = 3221.3743f;
inline constexpr float TANK_CORRIDOR_LEFT_Y = 513.0f;
inline constexpr float TANK_HOLD_RIGHT_X = 3220.0706f;
inline constexpr float TANK_CORRIDOR_RIGHT_Y = 490.0f;
inline constexpr float RAID_CORRIDOR_LEFT_Y = 551.0f;
inline constexpr float RAID_CORRIDOR_RIGHT_Y = 535.5f;
inline constexpr float CORRIDOR_ARRIVAL_TOLERANCE = 2.0f;
inline constexpr float TANK_ARRIVAL_TOLERANCE = 1.0f;

inline constexpr float FISSURE_CLEAR_RADIUS = 8.0f;
inline constexpr float FISSURE_STEP_MARGIN = 2.0f;

inline constexpr float MAIN_TANK_DRAG_X = 3220.9905f;
inline constexpr float MAIN_TANK_DRAG_Y = 485.262f;
inline constexpr float MAIN_TANK_DRAG_TOLERANCE = 2.0f;
inline constexpr uint32 MAIN_TANK_DRAG_DWELL_MS = 5000;
inline constexpr uint32 MAIN_TANK_DRAG_TIMEOUT_MS = 45000;

inline constexpr float SARTHARION_CONE_DEGREES = 82.0f;
inline constexpr float SARTHARION_CONE_MARGIN_DEGREES = 16.0f;
inline constexpr float FLAME_BREATH_RANGE = 60.0f;
inline constexpr float TAIL_LASH_RANGE = 30.0f;
inline constexpr float FLANK_STAND_BACK = 2.0f;
inline constexpr float OFFTANK_PILE_BACK = 1.0f;
inline constexpr float SARTHARION_ENRAGE_PCT = 30.0f;

inline constexpr float DRAKE_BREATH_RANGE = 15.0f;
inline constexpr float DRAKE_REAR_GATE_DEGREES = 140.0f;
inline constexpr float DRAKE_REAR_DRAW_DEGREES = 30.0f;
inline constexpr float DRAKE_BREATH_DEGREES = 60.0f;
inline constexpr float DRAKE_BREATH_MARGIN_DEGREES = 30.0f;

inline constexpr uint32 LOOSE_DRAKE_MS = 1000;
inline constexpr uint32 REGAINED_DRAKE_MS = 4000;

inline constexpr float RANGE_MARKER_SAFE_RADIUS = 36.0f;

inline constexpr float PLATFORM_MIN_Y = 487.0f;
inline constexpr float PLATFORM_MAX_Y = 569.0f;
inline constexpr float PLATFORM_MIN_X_SOUTH = 3220.0f;
inline constexpr float PLATFORM_MIN_X_CORE = 3227.0f;
inline constexpr float PLATFORM_MAX_X_TIP = 3231.0f;
inline constexpr float PLATFORM_MAX_X_NECK = 3242.0f;
inline constexpr float PLATFORM_MAX_X_SOUTH = 3250.0f;
inline constexpr float PLATFORM_MAX_X_CORE = 3266.0f;
inline constexpr float PLATFORM_MAX_X_WIDE = 3268.0f;
inline constexpr float PLATFORM_TIP_MAX_Y = 492.0f;
inline constexpr float PLATFORM_NECK_MAX_Y = 496.0f;
inline constexpr float PLATFORM_SOUTH_MAX_Y = 504.0f;
inline constexpr float PLATFORM_WIDE_MIN_Y = 520.0f;
inline constexpr float PLATFORM_WIDE_MAX_Y = 566.0f;
inline constexpr float OFF_PLATFORM_MARGIN = 1.0f;

inline constexpr float ROOM_MIN_X = 3208.0f;
inline constexpr float ROOM_MAX_X = 3286.0f;
inline constexpr float ROOM_MIN_Y = 474.0f;
inline constexpr float ROOM_MAX_Y = 591.0f;
inline constexpr float ROOM_MAX_Z = 65.0f;

inline constexpr float RAID_ENTRY_ANCHOR_X = 3228.58f;
inline constexpr float RAID_LINE_OFFSET_X = 20.0f;
inline constexpr float OFFTANK_EAST_OFFSET = 4.0f;
inline constexpr float RAID_LINE_TOLERANCE_X = 8.0f;

inline constexpr float ROOM_SEARCH_RADIUS = 200.0f;

inline constexpr uint32 PULL_WINDOW_MS = 10000;
inline constexpr uint32 REALM_REENGAGE_MS = 10000;

inline constexpr float MAIN_TANK_COOLDOWN_PANIC_PCT = 25.0f;

inline constexpr float LAVA_BLAZE_TAUNT_RANGE = 30.0f;
inline constexpr float SHADRON_PICKUP_RIGHT_X = 3263.5f;
inline constexpr float TRANQUILIZING_SHOT_RANGE = 35.0f;

inline constexpr float SARTHARION_THREAT_CAP = 0.9f;
inline constexpr float SARTHARION_THREAT_RELEASE = 0.8f;
inline constexpr float SARTHARION_AREA_THREAT_REACH = 30.0f;

Unit* GetSartharion(Player* bot);
bool SartharionEncounterActive(Player* bot);
uint32 EncounterElapsedMs(Player* bot);

bool OnThePlatform(Player* bot);

bool InsideRoom(WorldObject const* object);
bool OffThePlatform(Player* bot);
float PlatformMaxX(float y);
float PlatformMinX(float y);
void ClampToPlatform(float& x, float& y);
void ClampToRangeMarker(float& x, float& y);
void ClampDestination(float& x, float& y);
bool ResolveMoveDestination(Player* bot, float& x, float& y, float& z, bool rejectOnCollision);

Unit* FindUnitByEntries(Player* bot, std::vector<uint32> const& entries, float radius,
                        bool requireSelectable = true);
bool IsDrakeEntry(uint32 entry);

Player* GetOffTank(Player* bot);
bool IsOffTank(Player* bot);

bool InSartharionCone(Unit* boss, Position const& point);
bool InFlameBreath(Unit* boss, Position const& point);
bool InTailLashAtRest(Unit* boss, Position const& point);
float FacingAtRest(Unit* boss);
}

#endif
