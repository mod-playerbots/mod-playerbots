/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_SETHSHARED_H
#define PLAYERBOTS_SETHSHARED_H

#include "Common.h"
#include "Position.h"
#include <type_traits>

class Player;
class Unit;

namespace SethShared
{

template <typename T, std::enable_if_t<std::is_enum_v<T>, int> = 0>
constexpr uint32 Id(T value)
{
    return static_cast<uint32>(value);
}

// Boss ids from sethekk_halls.h. The instance script uses them on both difficulties, although
// DungeonEncounter.dbc gives Ikiss 1 on normal, which has no Anzu.
enum class SethBosses : uint32
{
    DATA_DARKWEAVER_SYTH = 0,
    DATA_ANZU            = 1,
    DATA_IKISS           = 2,
};

enum class SethSpells : uint32
{
    // Druid
    SPELL_REJUVENATION_RANK_1 = 774,

    // Shaman
    SPELL_TREMOR_TOTEM        = 8143,

    // Anzu
    SPELL_SPELL_BOMB          = 40303,
    SPELL_BANISH_ANZU         = 42354,

    // Talon King Ikiss
    SPELL_ARCANE_BUBBLE       = 9438,
};

enum class SethNpcs : uint32
{
    // Trash
    NPC_CHARMING_TOTEM        = 20343,

    // Darkweaver Syth
    NPC_DARKWEAVER_SYTH       = 18472,

    // Anzu
    NPC_ANZU                  = 23035,
    NPC_HAWK_SPIRIT           = 23134,
    NPC_FALCON_SPIRIT         = 23135,
    NPC_EAGLE_SPIRIT          = 23136,
};

// Shared

Unit* GetSethBoss(Player* bot, SethBosses boss);

// Trash

// Charming Totem charms the closest player within 40 yd.
inline constexpr float CHARMING_TOTEM_SEARCH_RADIUS = 40.0f;

// Anzu

inline constexpr uint32 REJUVENATION_SPELL_ICON_ID = 64;
// Rejuvenation reaches about 43 yd to a spirit (40 yd plus both combat reaches).
inline constexpr float BIRD_SPIRIT_SEARCH_RADIUS = 50.0f;

// Talon King Ikiss

// The southwest pillar in Ikiss's room, which bots put between themselves and Arcane Explosion.
inline Position const PILLAR_CENTER = { 23.730f, 309.230f };
// The tank brings Ikiss here, just north of the pillar, so everybody starts close to cover.
inline Position const PILLAR_POSITION = { 35.538f, 309.573f, 25.086f };
inline constexpr float IKISS_ARRIVAL_DISTANCE = 2.0f;
// Ranged move to IKISS_RANGED_DISTANCE from Ikiss's victim when they are more than
// IKISS_RANGED_MAX_DISTANCE away.
inline constexpr float IKISS_RANGED_DISTANCE = 10.0f;
inline constexpr float IKISS_RANGED_MAX_DISTANCE = 15.0f;
// The minimum and maximum radii at which bots run around the pillar. The pillar itself extends
// about 9 yd from its center.
inline constexpr float PILLAR_RING_MIN_RADIUS = 10.0f;
inline constexpr float PILLAR_RING_MAX_RADIUS = 13.0f;
// If a bot is outside the minimum or maximum radius, it moves to the closer of the two join radii.
inline constexpr float PILLAR_RING_INNER_JOIN_RADIUS = 11.0f;
inline constexpr float PILLAR_RING_OUTER_JOIN_RADIUS = 12.0f;
// Bots circle the pillar to get Ikiss back in sight only if they are within this distance of its
// center. Walls and the other pillars start to get in the way past 22 yd.
inline constexpr float PILLAR_CIRCLING_MAX_RADIUS = 20.0f;
inline constexpr float PILLAR_ANGULAR_STEP = static_cast<float>(M_PI) / 8.0f; // 22.5°
inline constexpr float PILLAR_ANGULAR_TOLERANCE = 0.105f; // about 6°
// 5x the distance a bot runs in a 100ms AI tick, which allows for speed boosts and lag.
inline constexpr float PATH_STEP_DISTANCE = 3.5f;

bool GetStepAroundPillar(Player* bot, float targetAngle, float& stepX, float& stepY);

}

#endif
