/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_OSGEOMETRY_H
#define _PLAYERBOT_OSGEOMETRY_H

#include "RaidGeometry.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ObsidianSanctum
{
using namespace RaidRows;

inline constexpr float SARTHARION_CONE_DEGREES = 82.0f;
inline constexpr float SARTHARION_CONE_MARGIN_DEGREES = 16.0f;
inline constexpr float SARTHARION_FRONT_MARGIN_DEGREES = 4.0f;
inline constexpr float FLAME_BREATH_RANGE = 60.0f;
inline constexpr float TAIL_LASH_RANGE = 30.0f;

inline constexpr float DRAKE_BREATH_RANGE = 15.0f;
inline constexpr float DRAKE_BREATH_DEGREES = 60.0f;
inline constexpr float DRAKE_BREATH_MARGIN_DEGREES = 30.0f;
inline constexpr float DRAKE_REAR_GATE_DEGREES = 140.0f;

inline bool InFrontArc(Stance const& boss, Point point, float marginDegrees = SARTHARION_CONE_MARGIN_DEGREES)
{
    return Distance(boss.at, point) <= FLAME_BREATH_RANGE &&
           InArc(boss, point, SARTHARION_CONE_DEGREES + marginDegrees);
}

inline bool InTailLash(Stance const& boss, Point point)
{
    return Distance(boss.at, point) <= TAIL_LASH_RANGE &&
           !InArc(boss, point, 360.0f - SARTHARION_CONE_DEGREES - SARTHARION_CONE_MARGIN_DEGREES);
}

inline bool InDrakeBreath(Stance const& drake, Point point)
{
    return Distance(drake.at, point) <= DRAKE_BREATH_RANGE &&
           InArc(drake, point, DRAKE_BREATH_DEGREES + DRAKE_BREATH_MARGIN_DEGREES);
}

inline bool BehindDrake(Stance const& drake, Point point)
{
    return !InArc(drake, point, 2.0f * DRAKE_REAR_GATE_DEGREES);
}

enum class Wave : std::uint8_t
{
    None,
    Left,
    Right
};

inline constexpr std::array<std::int32_t, 9> LEFT_WAVE_Y = {476, 484, 492, 524, 532, 540, 572, 580, 588};
inline constexpr std::array<std::int32_t, 6> RIGHT_WAVE_Y = {500, 508, 516, 548, 556, 564};
inline constexpr float WAVE_HALF_WIDTH = 8.5f;
inline constexpr float CORRIDOR_ARRIVAL_TOLERANCE = 2.0f;

inline Wave WaveOfLane(std::int32_t y)
{
    if (std::find(LEFT_WAVE_Y.begin(), LEFT_WAVE_Y.end(), y) != LEFT_WAVE_Y.end())
        return Wave::Left;

    return std::find(RIGHT_WAVE_Y.begin(), RIGHT_WAVE_Y.end(), y) != RIGHT_WAVE_Y.end() ? Wave::Right : Wave::None;
}

inline bool WaveClears(float y, Wave wave)
{
    auto const clearOf = [y](auto const& lanes)
    {
        return std::none_of(lanes.begin(), lanes.end(), [y](std::int32_t lane)
                            { return std::abs(y - lane) < WAVE_HALF_WIDTH + CORRIDOR_ARRIVAL_TOLERANCE; });
    };
    return wave == Wave::None || (wave == Wave::Left ? clearOf(LEFT_WAVE_Y) : clearOf(RIGHT_WAVE_Y));
}

inline constexpr Point SAFE_AREA_SOUTH = {3244.140f, 512.597f};
inline constexpr Point SAFE_AREA_NORTH = {3242.840f, 553.979f};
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

inline float PlatformMinX(float y) { return y < PLATFORM_WIDE_MIN_Y ? PLATFORM_MIN_X_SOUTH : PLATFORM_MIN_X_CORE; }

inline float PlatformMaxX(float y)
{
    if (y < PLATFORM_TIP_MAX_Y)
        return PLATFORM_MAX_X_TIP;

    if (y < PLATFORM_NECK_MAX_Y)
        return PLATFORM_MAX_X_NECK;

    if (y < PLATFORM_SOUTH_MAX_Y)
        return PLATFORM_MAX_X_SOUTH;

    return y >= PLATFORM_WIDE_MIN_Y && y <= PLATFORM_WIDE_MAX_Y ? PLATFORM_MAX_X_WIDE : PLATFORM_MAX_X_CORE;
}

inline bool OffThePlatform(Point point)
{
    return point.y < PLATFORM_MIN_Y - OFF_PLATFORM_MARGIN || point.y > PLATFORM_MAX_Y + OFF_PLATFORM_MARGIN ||
           point.x < PlatformMinX(point.y) - OFF_PLATFORM_MARGIN ||
           point.x > PlatformMaxX(point.y) + OFF_PLATFORM_MARGIN;
}

inline Point ClampedToPlatform(Point point)
{
    float const y = std::clamp(point.y, PLATFORM_MIN_Y, PLATFORM_MAX_Y);
    return {std::clamp(point.x, PlatformMinX(y), PlatformMaxX(y)), y};
}

inline Point Clamped(Point point)
{
    point = ClampedToPlatform(point);

    float const south = std::abs(point.y - SAFE_AREA_SOUTH.y);
    float const north = std::abs(point.y - SAFE_AREA_NORTH.y);
    Point const& marker = north < south ? SAFE_AREA_NORTH : SAFE_AREA_SOUTH;
    float const offset = std::min(north, south);
    if (offset >= RANGE_MARKER_SAFE_RADIUS)
        return ClampedToPlatform(Ahead(marker, Bearing(marker, point), RANGE_MARKER_SAFE_RADIUS));

    float const chord = std::sqrt(RANGE_MARKER_SAFE_RADIUS * RANGE_MARKER_SAFE_RADIUS - offset * offset);
    return {std::clamp(point.x, marker.x - chord, marker.x + chord), point.y};
}

inline constexpr float CLAMP_SLACK = 0.5f;

inline bool StandsOnPlatform(Point point)
{
    Point const held = Clamped(point);
    return std::abs(held.x - point.x) + std::abs(held.y - point.y) <= CLAMP_SLACK;
}
}

#endif
