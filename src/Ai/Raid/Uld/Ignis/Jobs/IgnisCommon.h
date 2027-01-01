/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIGNISCOMMON_H
#define PLAYERBOTS_ULDIGNISCOMMON_H

#include "Position.h"
#include "RaidFight.h"
#include "RaidRows.h"
#include "UldData.h"
#include <vector>

namespace UldIgnis
{
using namespace RaidRows;

enum UlduarIgnisIds
{
    NPC_IGNIS = 33118,
    NPC_IGNIS_IRON_CONSTRUCT = 33121,
    NPC_IGNIS_SCORCHED_GROUND = 33123,

    SPELL_IGNIS_CONSTRUCT_INACTIVE = 38757,
    SPELL_IGNIS_SCORCH = 62546,
    SPELL_IGNIS_SCORCH_25 = 63474,
    SPELL_IGNIS_FLAME_JETS = 62680,
    SPELL_IGNIS_FLAME_JETS_25 = 63472,
    SPELL_IGNIS_MOLTEN = 62373,
    SPELL_IGNIS_BRITTLE_10 = 62382,
    SPELL_IGNIS_BRITTLE_25 = 67114,
    SPELL_IGNIS_SLAG_POT_10 = 62717,
    SPELL_IGNIS_SLAG_POT_25 = 63477,
};

inline constexpr float ULDUAR_IGNIS_WATER_BRITTLE_RADIUS = 18.0f;
inline constexpr float ULDUAR_IGNIS_WATER_STANDOFF = 12.0f;

inline constexpr float ULDUAR_IGNIS_SCORCHED_GROUND_PARK_DISTANCE = 3.0f;
inline constexpr float ULDUAR_IGNIS_SCORCHED_GROUND_INERT_WATER_RADIUS = 25.0f;

inline constexpr float ULDUAR_IGNIS_AVOID_RADIUS = 15.0f;

inline constexpr float ULDUAR_IGNIS_ROOM_SEARCH_RADIUS = 200.0f;

inline constexpr float ULDUAR_IGNIS_TANK_RADIUS = 9.5f;
inline constexpr float ULDUAR_IGNIS_TANK_SPOT_TOLERANCE = 2.0f;
inline constexpr float ULDUAR_IGNIS_TANK_DRAG_LEG = 5.0f;
inline constexpr uint8 ULDUAR_IGNIS_TANK_ARC_SLOTS = 3;
inline constexpr float ULDUAR_IGNIS_TANK_ARC_STEP = RAID_PI / 3.0f;
inline constexpr float ULDUAR_IGNIS_TANK_BEARING = -RAID_PI / 2.0f;

inline constexpr int32 ULDUAR_IGNIS_BRITTLE_MELEE_FALLBACK_MS = 7000;

inline constexpr float ULDUAR_IGNIS_SLAG_POT_HEAL_HP_PCT = 85.0f;

extern const Position ULDUAR_IGNIS_BOSS_ANCHOR;
extern const Position ULDUAR_IGNIS_WATER_POOL_WEST;
extern const Position ULDUAR_IGNIS_WATER_POOL_EAST;

struct IgnisView
{
    Creature* boss = nullptr;
    bool engaged = false;
    std::optional<std::vector<Creature*>> constructs;
    std::optional<std::vector<Creature*>> patches;
};

IgnisView const& ViewOf(Player* bot);
bool Engaged(Player* bot);
bool HasEither(Unit const* unit, uint32 spell10, uint32 spell25);
bool RidesSlagPot(Player* bot);
bool CastFirst(Player* bot, std::vector<std::string> const& spells, Unit* target);

std::vector<Creature*> ActiveConstructs(Player* bot);
std::vector<Creature*> const& ConstructsSeen(Player* bot);
std::vector<Creature*> const& LitPatches(Player* bot);
bool IsActivated(Unit const* construct);
bool IsMolten(Unit const* construct);
bool IsBrittle(Unit const* construct);

Position OnFloor(Player* bot, Point at, float searchZ, float fallbackZ);
}

#endif
