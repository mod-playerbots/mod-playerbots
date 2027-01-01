/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDRAZORSCALECOMMON_H
#define PLAYERBOTS_ULDRAZORSCALECOMMON_H

#include "RaidFight.h"
#include "RaidRows.h"
#include "RazorscaleActions.h"
#include "UldData.h"
#include <optional>
#include <vector>

namespace UldRazorscale
{
using namespace RaidRows;

enum RazorscaleIds : uint32
{
    UNIT_DARK_RUNE_SENTINEL = 33846,
    UNIT_DARK_RUNE_WATCHER = 33453,
    UNIT_DARK_RUNE_GUARDIAN = 33388,
    UNIT_DEVOURING_FLAME = 34188,

    GO_RAZORSCALE_HARPOON_1 = 194519,
    GO_RAZORSCALE_HARPOON_2 = 194541,
    GO_RAZORSCALE_HARPOON_3 = 194542,
    GO_RAZORSCALE_HARPOON_4 = 194543,

    SPELL_SENTINEL_WHIRLWIND = 63806,
    SPELL_STUN_AURA = 62794,
    SPELL_FUSE_ARMOR = 64821,
};

inline constexpr uint32 FUSEARMOR_THRESHOLD = 2;

inline constexpr float DEVOURING_FLAME_RADIUS = 5.0f;
inline constexpr float DEVOURING_FLAME_CLEAR_RADIUS = DEVOURING_FLAME_RADIUS + 2.0f;
inline constexpr float DEVOURING_FLAME_STEP_CLEAR = DEVOURING_FLAME_CLEAR_RADIUS + 1.0f;
inline constexpr float DEVOURING_FLAME_STAND_CLEAR = DEVOURING_FLAME_CLEAR_RADIUS + 2.0f;
inline constexpr float DEVOURING_FLAME_GENERIC_REACH = 10.0f;
inline constexpr float DEVOURING_FLAME_AIRBORNE_TANK_SCALE = 2.3f;

inline constexpr float SENTINEL_AVOID_RADIUS = 8.0f;

inline constexpr Point RAZORSCALE_ARENA_CENTER{587.54f, -175.04f};
inline constexpr float RAZORSCALE_ARENA_RADIUS = 30.0f;
inline constexpr float RAZORSCALE_ARENA_LEASH_MARGIN = 25.0f;
inline constexpr float RAZORSCALE_ARENA_RETURN_INSET = 10.0f;

inline constexpr float RAZORSCALE_PERMANENT_GROUND_HEALTH_PCT = 50.0f;
inline constexpr Stance RAZORSCALE_LANDING{{585.401f, -173.543f}, RAID_PI / 2.0f};
inline constexpr float RAZORSCALE_LANDING_Z = 391.642f;
inline constexpr float RAZORSCALE_LANDING_TOLERANCE = 5.0f;

inline constexpr float RAZORSCALE_STAND_RADIUS = 20.0f;
inline constexpr float RAZORSCALE_STAND_MIN = 14.5f;
inline constexpr float RAZORSCALE_STAND_MAX = 25.0f;
inline constexpr float RAZORSCALE_STAND_FIRST_BEARING = RAID_PI / 3.0f;
inline constexpr float RAZORSCALE_STAND_STEP = RAID_PI / 12.0f;
inline constexpr int RAZORSCALE_STANDS = 17;
inline constexpr float RAZORSCALE_RANGED_STACK_RADIUS = 12.0f;

inline constexpr int RAZORSCALE_ASSIST_TANK_SLOTS = 3;

inline constexpr float FLAME_BREATH_CONE_DEG = 90.0f;
inline constexpr float FLAME_BREATH_RANGE = 40.0f;

inline constexpr float HARPOON_SEARCH_RANGE = 200.0f;

struct RazorscaleBossHelper
{
    static constexpr float RAZORSCALE_FLYING_Z_THRESHOLD = 440.0f;

    static bool IsGroundPhaseFor(Unit* boss);
    static bool IsFlyingPhaseFor(Unit* boss);
};

struct RazorscaleView
{
    Unit* boss = nullptr;
    std::optional<std::vector<Creature*>> creatures;
    std::optional<std::vector<Creature*>> flames;
    std::optional<float> flameScale;
    std::optional<Unit*> add;
    std::optional<Unit*> target;
    std::optional<GameObject*> harpoon;
};

class RazorscaleScan
{
public:
    explicit RazorscaleScan(PlayerbotAI* botAI) : _botAI(botAI) {}
    RazorscaleView& View();

private:
    PlayerbotAI* _botAI;
    uint32 _tick = 0;
    RazorscaleView _view;
};

RazorscaleView& ViewOf(Player* bot);
bool IsAirborne(Unit* boss);
std::vector<Creature*> const& CreaturesNear(Player* bot);
std::vector<Creature*> CreaturesNear(Player* bot, uint32 entry);
std::vector<float> Fan(float middle, float step, int stepsPerSide);
}

#endif
