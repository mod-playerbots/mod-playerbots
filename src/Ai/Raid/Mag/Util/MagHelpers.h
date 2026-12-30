/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_MAGHELPERS_H
#define PLAYERBOTS_MAGHELPERS_H

#include "Common.h"
#include "EncounterHelpers.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <optional>
#include <type_traits>
#include <unordered_map>
#include <vector>

class Creature;
class GameObject;
class Player;
class PlayerbotAI;
class Unit;

namespace MagHelpers
{

template <typename T, std::enable_if_t<std::is_enum_v<T>, int> = 0>
constexpr uint32 Id(T value)
{
    return static_cast<uint32>(value);
}

// Boss id from magtheridons_lair.h, matching DungeonEncounter.dbc's encounterIndex.
enum class MagBosses : uint32
{
    DATA_MAGTHERIDON = 0,
};

enum class MagSpells : uint32
{
    // Magtheridon
    SPELL_SHADOW_CAGE       = 30205,
    SPELL_SHADOW_GRASP      = 30410,
    SPELL_BLAST_NOVA        = 30616,
    SPELL_DEBRIS_VISUAL     = 30632, // Marks where Debris will land in 5s
    SPELL_QUAKE             = 30657,
};

enum class MagNpcs : uint32
{
    NPC_HELLFIRE_CHANNELER = 17256,
    NPC_MAGTHERIDON        = 17257,
    NPC_BURNING_ABYSSAL    = 17454,
};

enum class MagObjects : uint32
{
    GO_MANTICRON_CUBE = 181713,
    GO_BLAZE          = 181832,
};

struct CubeInfo
{
    ObjectGuid guid;
    float x;
    float y;
};

inline constexpr uint32 MAG_CACHE_INTERVAL_MS = 200;
inline constexpr float MAG_ARRIVAL_DISTANCE = 2.0f;

inline constexpr uint32 SOUTH_CHANNELER_DB_GUID     = 90978;
inline constexpr uint32 WEST_CHANNELER_DB_GUID      = 90979;
inline constexpr uint32 NORTHWEST_CHANNELER_DB_GUID = 90980;
inline constexpr uint32 EAST_CHANNELER_DB_GUID      = 90982;
inline constexpr uint32 NORTHEAST_CHANNELER_DB_GUID = 90981;

// Measured from Magtheridon's spawn point. The walls are within about 50 yd of it, and the door is
// 54 yd away, so 55 yd covers the whole room.
inline constexpr float MAG_ROOM_SEARCH_RADIUS = 55.0f;
// Hold DPS cooldowns until the south Channeler, the first in the kill order, drops to this health.
inline constexpr float CHANNELER_ENGAGED_HEALTH_PCT = 80.0f;
// Hold DPS for this long after Magtheridon first becomes attackable.
inline constexpr uint32 MAG_DPS_HOLD_MS = 8 * IN_MILLISECONDS;
// Magtheridon casts Blast Nova 55.65s after he breaks free (when the Shadow Cage aura is removed)
// and then every 54.35-55.4s. Cube clickers go wait by their cubes once this much time has passed
// since the last Blast Nova. For the first Blast Nova, the time counts from when he broke free.
inline constexpr uint32 BLAST_NOVA_INTERIM_MS = 48 * IN_MILLISECONDS;
// How far from the center of their cubes the clickers wait for Blast Nova.
inline constexpr float CUBE_WAIT_DISTANCE = 10.0f;
// When a bot queues an action and pauses its AI for the same amount of time, either one can go
// first. Pausing for one extra world update makes sure it's the queued action.
inline constexpr uint32 ONE_WORLD_UPDATE_MS = 50;
// Debris hits players within 8 yd of where it lands, center to center.
inline constexpr float DEBRIS_HAZARD_RADIUS = 8.0f;
inline constexpr float DEBRIS_CLEARANCE = DEBRIS_HAZARD_RADIUS + 2.0f;
// Distance for the multiplier, which is wider than the avoidance so bots don't run back in.
inline constexpr float DEBRIS_SUPPRESSION_RADIUS = DEBRIS_CLEARANCE + 5.0f;
// Measured from the bot, so it has to cover the whole room, which is 98 yd at its widest.
inline constexpr float DEBRIS_SEARCH_RADIUS = 100.0f;
// Blaze drops a fire at a random player's position, and its Conflagration burns everybody within
// 5 yd of it for 8s, even if they move out.
inline constexpr float CONFLAGRATION_HAZARD_RADIUS = 5.0f;
inline constexpr float MAGTHERIDON_RANGED_SPREAD_DISTANCE = CONFLAGRATION_HAZARD_RADIUS + 1.0f;
// Magtheridon casts Quake 28.3s after he breaks free and then every 56.3-64.3s. Each cast delays
// the next Blast Nova by ~7s (6999ms in the boss script).
inline constexpr uint32 QUAKE_DELAY_MS = 6999;
// At 30% HP, Magtheridon brings the ceiling down on players, dealing 5,250+ damage and a 2s stun.
inline constexpr float CEILING_COLLAPSE_HP_PCT = 30.0f;
// The ceiling collapse delays Quake and Blast Nova by 18s.
inline constexpr uint32 CEILING_COLLAPSE_DELAY_MS = 18 * IN_MILLISECONDS;

inline Position const MAGTHERIDON_SPAWN_POSITION =       { -18.701f,   2.241f, -0.321f,   0.0f };
// Where the main tank waits for Magtheridon to break free, southeast-ish of him.
inline Position const WAITING_FOR_MAGTHERIDON_POSITION = { -31.962f,  -8.514f, -0.304f, 0.657f };
// The tank position is up against the eastern wall.
inline Position const MAGTHERIDON_TANK_POSITION =        {  -6.147f, -37.812f, -0.411f,   0.0f };
inline Position const NW_CHANNELER_TANK_POSITION =       { -11.764f,  30.818f, -0.411f,   0.0f };
inline Position const NE_CHANNELER_TANK_POSITION =       { -12.490f, -26.211f, -0.411f,   0.0f };

Unit* GetMagtheridon(Player* bot);
std::vector<CubeInfo> GetManticronCubes(Player* bot);
Creature* GetChanneler(Player* bot, uint32 dbGuid);
GuidVector FindBurningAbyssalGuids(Player* bot);
std::vector<Unit*> GetBurningAbyssals(Player* bot);
bool IsMagtheridonActive(Unit* magtheridon);
bool IsAnyChannelerAlive(Player* bot);
bool IsMagtheridonReleasePending(Player* bot, Unit* magtheridon);
bool IsMagtheridonDpsHoldActive(Player* bot, Unit* magtheridon);
Unit* GetMagtheridonPetTarget(PlayerbotAI* botAI, Creature* pet);
bool IsCubeClicker(Player* bot);
bool IsBlastNovaCasting(Unit* magtheridon);
bool IsBlastNovaInterimOver(uint32 instanceId);
bool IsCeilingCollapsed(Player* bot);
std::vector<Position> FindDebrisPositions(Player* bot);
bool GetActiveDebrisPosition(PlayerbotAI* botAI, Position& debris);
bool IsPositionInActiveDebris(
    PlayerbotAI* botAI, float x, float y, float radius = DEBRIS_CLEARANCE);
std::vector<GameObject*> GetActiveConflagrations(PlayerbotAI* botAI);
bool IsPositionInConflagration(std::vector<GameObject*> const& blazes, float x, float y);
bool IsPositionInActiveConflagration(PlayerbotAI* botAI, float x, float y);

// Shared encounter state

struct MagInstanceState
{
    std::optional<uint32> magDpsHoldStartMs;
    std::optional<uint32> blastNovaStartMs;
    // Total Quake and ceiling collapse delays since blastNovaStartMs. They're kept separate because
    // adding them to blastNovaStartMs could put it in the future, which breaks getMSTimeDiff.
    uint32 blastNovaDelayMs = 0;
    bool wasCastingBlastNova = false;
    bool ceilingCollapseApplied = false;
    std::unordered_map<ObjectGuid, CubeInfo> botToCubeAssignments;
    EncounterHelpers::InstanceObjectList burningAbyssals;
};

MagInstanceState& MagState(uint32 instanceId);
bool MagResetInstance(uint32 instanceId);

}

#endif
