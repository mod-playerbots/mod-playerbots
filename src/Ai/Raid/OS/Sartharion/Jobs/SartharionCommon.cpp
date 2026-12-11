/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionCommon.h"

#include "Creature.h"
#include "EncounterHelpers.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "SartharionState.h"
#include "Timer.h"
#include "Unit.h"

#include <algorithm>
#include <cmath>
#include <list>

namespace OsSartharion
{
namespace
{
float SartharionConeArc()
{
    return (SARTHARION_CONE_DEGREES + SARTHARION_CONE_MARGIN_DEGREES) * static_cast<float>(M_PI) / 180.0f;
}

Position AtRest(Unit* boss)
{
    Position atRest = boss->GetPosition();
    atRest.SetOrientation(FacingAtRest(boss));
    return atRest;
}

bool InTailLash(Position const& stance, Position const& point)
{
    float const front = 2.0f * static_cast<float>(M_PI) - SartharionConeArc();
    return stance.GetExactDist2d(&point) <= TAIL_LASH_RANGE && !stance.HasInArc(front, &point);
}
}

Position const SAFE_AREA_SOUTH = {3244.140f, 512.597f, 58.6534f, 0.0f};
Position const SAFE_AREA_NORTH = {3242.840f, 553.979f, 58.8272f, 0.0f};
Position const TENEBRON_LANDING = {3249.750f, 566.952f, 59.4240f, 0.0f};
Position const SHADRON_LANDING = {3230.496f, 533.000f, 59.5600f, 0.0f};
Position const VESPERON_LANDING = {3269.713f, 532.791f, 59.5130f, 0.0f};

Position const TENEBRON_TANK_SPOT = {3266.0000f, 561.00000f, 58.4800f, 0.0f};
Position const SHADRON_TANK_SPOT = {3228.9385f, 534.65955f, 59.5600f, 0.0f};
Position const VESPERON_TANK_SPOT = {3266.0000f, 556.00000f, 59.5130f, 0.0f};
Position const SHADRON_PICKUP_SPOT = {3259.0000f, 551.50000f, 59.0000f, 0.0f};
Position const OFFTANK_IDLE_SPOT = {3249.8467f, 563.38010f, 59.4240f, 0.0f};

Unit* GetSartharion(Player* bot)
{
    if (!bot || bot->GetMapId() != OS_MAP_ID)
        return nullptr;

    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance)
        return nullptr;

    Creature* boss = bot->GetMap()->GetCreature(instance->GetGuidData(OS_DATA_SARTHARION));
    if (!boss || !boss->IsAlive() || !bot->InSamePhase(boss) || boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) ||
        !InsideRoom(boss) || !bot->IsWithinDist(boss, ROOM_SEARCH_RADIUS))
        return nullptr;

    return boss;
}

bool SartharionEncounterActive(Player* bot)
{
    Unit* boss = GetSartharion(bot);
    return boss && boss->IsInCombat();
}

uint32 EncounterElapsedMs(Player* bot)
{
    SartharionEncounterState const* state = SartharionStateOf(bot);
    return state && state->fightStartMs ? getMSTimeDiff(state->fightStartMs, getMSTime()) : 0;
}

bool OnThePlatform(Player* bot) { return bot->GetMapId() == OS_MAP_ID && !HasTwilightShift(bot); }

bool InsideRoom(WorldObject const* object)
{
    if (!object)
        return false;

    return object->GetPositionX() >= ROOM_MIN_X && object->GetPositionX() <= ROOM_MAX_X &&
           object->GetPositionY() >= ROOM_MIN_Y && object->GetPositionY() <= ROOM_MAX_Y &&
           object->GetPositionZ() <= ROOM_MAX_Z;
}

bool OffThePlatform(Player* bot)
{
    if (!bot)
        return false;

    float const y = bot->GetPositionY();
    if (y < PLATFORM_MIN_Y - OFF_PLATFORM_MARGIN || y > PLATFORM_MAX_Y + OFF_PLATFORM_MARGIN)
        return true;

    float const x = bot->GetPositionX();
    return x < PlatformMinX(y) - OFF_PLATFORM_MARGIN || x > PlatformMaxX(y) + OFF_PLATFORM_MARGIN;
}

float PlatformMaxX(float y)
{
    if (y < PLATFORM_TIP_MAX_Y)
        return PLATFORM_MAX_X_TIP;

    if (y < PLATFORM_NECK_MAX_Y)
        return PLATFORM_MAX_X_NECK;

    if (y < PLATFORM_SOUTH_MAX_Y)
        return PLATFORM_MAX_X_SOUTH;

    if (y >= PLATFORM_WIDE_MIN_Y && y <= PLATFORM_WIDE_MAX_Y)
        return PLATFORM_MAX_X_WIDE;

    return PLATFORM_MAX_X_CORE;
}

float PlatformMinX(float y) { return y < PLATFORM_WIDE_MIN_Y ? PLATFORM_MIN_X_SOUTH : PLATFORM_MIN_X_CORE; }

void ClampToPlatform(float& x, float& y)
{
    y = std::clamp(y, PLATFORM_MIN_Y, PLATFORM_MAX_Y);
    x = std::clamp(x, PlatformMinX(y), PlatformMaxX(y));
}

void ClampToRangeMarker(float& x, float& y)
{
    Position const* anchor = nullptr;
    float bestChord = -1.0f;
    for (Position const* candidate : {&SAFE_AREA_SOUTH, &SAFE_AREA_NORTH})
    {
        float const dy = y - candidate->GetPositionY();
        float const chord = RANGE_MARKER_SAFE_RADIUS * RANGE_MARKER_SAFE_RADIUS - dy * dy;
        if (chord > bestChord)
        {
            bestChord = chord;
            anchor = candidate;
        }
    }

    if (!anchor)
        return;

    if (bestChord <= 0.0f)
    {
        float const dx = x - anchor->GetPositionX();
        float const dy = y - anchor->GetPositionY();
        float const dist = std::sqrt(dx * dx + dy * dy);
        if (dist < 0.01f)
            return;

        x = anchor->GetPositionX() + dx / dist * RANGE_MARKER_SAFE_RADIUS;
        y = anchor->GetPositionY() + dy / dist * RANGE_MARKER_SAFE_RADIUS;
        ClampToPlatform(x, y);
        return;
    }

    float const halfChord = std::sqrt(bestChord);
    x = std::clamp(x, anchor->GetPositionX() - halfChord, anchor->GetPositionX() + halfChord);
}

void ClampDestination(float& x, float& y)
{
    ClampToPlatform(x, y);
    ClampToRangeMarker(x, y);
}

bool ResolveMoveDestination(Player* bot, float& x, float& y, float& z, bool rejectOnCollision)
{
    z = bot->GetMapWaterOrGroundLevel(x, y, bot->GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = bot->GetPositionZ();

    return bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                          bot->GetPositionZ(), x, y, z, rejectOnCollision);
}

Unit* FindUnitByEntries(Player* bot, std::vector<uint32> const& entries, float radius, bool requireSelectable)
{
    if (!bot)
        return nullptr;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, entries, radius);

    Unit* nearest = nullptr;
    float best = 0.0f;
    for (Creature* creature : found)
    {
        if (!creature || !creature->IsAlive())
            continue;

        if (requireSelectable && creature->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            continue;

        if (!InsideRoom(creature))
            continue;

        float const dist = bot->GetExactDist2d(creature);
        if (!nearest || dist < best)
        {
            nearest = creature;
            best = dist;
        }
    }
    return nearest;
}

bool IsDrakeEntry(uint32 entry)
{
    return std::find(DRAKE_ENTRIES.begin(), DRAKE_ENTRIES.end(), entry) != DRAKE_ENTRIES.end();
}

Player* GetOffTank(Player* bot) { return EncounterHelpers::GetGroupAssistTank(bot, 0); }

bool IsOffTank(Player* bot) { return PlayerbotAI::IsAssistTankOfIndex(bot, 0, true); }

bool InSartharionCone(Unit* boss, Position const& point)
{
    if (!boss)
        return false;

    float const arc = SartharionConeArc();
    float const dist = boss->GetExactDist2d(point.GetPositionX(), point.GetPositionY());

    if (dist <= FLAME_BREATH_RANGE && boss->HasInArc(arc, &point))
        return true;

    return InTailLash(*boss, point);
}

bool InFlameBreath(Unit* boss, Position const& point)
{
    if (!boss || boss->GetExactDist2d(point.GetPositionX(), point.GetPositionY()) > FLAME_BREATH_RANGE)
        return false;

    float const arc = SartharionConeArc();
    return boss->HasInArc(arc, &point) || AtRest(boss).HasInArc(arc, &point);
}

bool InTailLashAtRest(Unit* boss, Position const& point) { return boss && InTailLash(AtRest(boss), point); }

float FacingAtRest(Unit* boss) { return boss->GetAngle(TANK_HOLD_LEFT_X, TANK_CORRIDOR_LEFT_Y); }
}
