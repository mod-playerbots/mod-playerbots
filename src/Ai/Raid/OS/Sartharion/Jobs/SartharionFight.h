/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONFIGHT_H
#define _PLAYERBOT_SARTHARIONFIGHT_H

#include "OSShared.h"
#include <optional>
#include <vector>

namespace OsSartharion
{
using namespace ObsidianSanctum;

inline constexpr Point SHADRON_TANK_SPOT = {3228.9385f, 534.65955f};
inline constexpr Point VESPERON_TANK_SPOT = {3266.0000f, 556.00000f};

inline constexpr float TANK_LEFT_X = 3221.3743f;
inline constexpr float TANK_LEFT_Y = 513.0f;
inline constexpr float TANK_RIGHT_X = 3220.0706f;
inline constexpr float TANK_RIGHT_Y = 490.0f;
inline constexpr float RAID_LEFT_Y = 551.0f;
inline constexpr float RAID_RIGHT_Y = 535.5f;

inline constexpr float RAID_LINE_X = 3248.58f;
inline constexpr float RAID_LINE_TOLERANCE = 8.0f;

inline constexpr float ROOM_SEARCH_RADIUS = 200.0f;
inline constexpr float BLAZE_TAUNT_RANGE = 30.0f;

inline constexpr uint32 PULL_WINDOW_MS = 10000;
inline constexpr uint32 PULL_FALLBACK_MS = 20000;

enum class SartharionMechanic : uint8
{
    None,
    Fissure,
    Tsunami,
    OffPlatform
};

struct FightView
{
    Unit* boss = nullptr;
    bool active = false;
    Wave wave = Wave::None;
    std::vector<Unit*> landed;
    Unit* inbound = nullptr;
    float landsInSeconds = 0.0f;
    Point landsAt;

    std::optional<std::vector<Creature*>> fissures;
    std::optional<Point> corridor;
    std::optional<SartharionMechanic> mechanic;
    std::optional<Unit*> pick;
    std::optional<float> rearSpread;
};

FightView& ViewOf(Player* bot);
void ForgetView(Player* bot);

bool OnThePlatform(Player* player);
bool Fighting(Player* bot);
bool InsideRoom(WorldObject const* object);
bool Targetable(Creature const* creature);
std::vector<Creature*> TargetsNear(Player* bot, std::vector<uint32> const& entries, float range);
Creature* NearestTarget(Player* bot, std::vector<uint32> const& entries, float range);
std::vector<Creature*> WavesFor(Player* bot);

Player* MainTankOf(Player* bot);
Player* OffTankOf(Player* bot);
bool IsOffTank(Player* player);
Player* HumanTankOn(Unit* unit);
bool IsFreeMelee(Player* bot);

bool IsDrake(Unit const* unit);
Unit* LandedDrake(Player* bot, uint32 entry);
bool DrakeGone(Player* bot, uint32 dataId);

Stance AtRest(Unit* boss);
bool InSartharionCone(Unit* boss, Point point);
bool InFlameBreath(Unit* boss, Point point, float marginDegrees = SARTHARION_CONE_MARGIN_DEGREES);

bool DamageImmune(Player* bot);
bool UnderTorment(Player* player);
}

#endif
