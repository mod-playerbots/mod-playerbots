/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_TOCANUBARAKSENDPLANNER_H
#define PLAYERBOTS_RAID_TOCANUBARAKSENDPLANNER_H

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "AnubarakPursuit.h"

namespace AnubarakSendPlanner
{
using AnubarakPursuit::Dist;
using AnubarakPursuit::Point;
using AnubarakPursuit::SegmentDist;

inline constexpr int HELD_PER_TANK = 2;
inline constexpr int32_t RETURN_LEAD_MS = 8000;
inline constexpr int32_t LANDING_LEAD_MS = 12000;
inline constexpr float SHOT_DAMAGE = 11000.0f;

inline int Need(int up, int upAboveLine, int returningSoon, int landing, bool held)
{
    int const over = held ? up + returningSoon + landing - HELD_PER_TANK : up;
    return std::clamp(over, 0, upAboveLine);
}

inline std::size_t Shooters(float aboveLinePct, float maxHealth)
{
    float const left = std::max(aboveLinePct, 0.0f) / 100.0f * maxHealth;
    return static_cast<std::size_t>(std::max(std::ceil(left / SHOT_DAMAGE), 1.0f));
}

inline constexpr float HOLD_RADII[] = {16.0f, 17.0f, 18.0f, 20.0f, 22.0f};
inline constexpr int HOLD_BEARINGS = 24;
inline constexpr float STOP_SHORT = 5.0f;
inline constexpr float CROWD_REACH = 9.0f;
inline constexpr float CROWD_COST = 2.5f;
inline constexpr float HEALER_FREE = 26.0f;
inline constexpr float HEALER_FAR_COST = 0.25f;
inline constexpr float HEALER_COST = 0.1f;
inline constexpr float WALK_COST = 0.15f;
inline constexpr float MEET_RADIUS = 9.0f;
inline constexpr float MEET_CLEAR = 8.4f;
inline constexpr float MEET_STEP = AnubarakPursuit::TWO_PI / 36.0f;

struct Limits
{
    float patchClear;
    float bossClear;
    float healerReach;
};

inline constexpr Limits LIMITS[] = {
    {16.0f, 19.0f, 34.0f}, {16.0f, 17.0f, 36.0f}, {15.5f, 15.0f, 38.0f}, {14.5f, 13.0f, 42.0f}};
inline constexpr float APART[] = {24.0f, 20.0f, 16.0f};

struct World
{
    Point patch[2];
    Point from[2];
    std::vector<Point> patches;
    std::vector<Point> bosses;
    std::vector<Point> healers;
    std::vector<Point> raid;
    Point centre;
    float floorRadius = 57.0f;
};

struct Candidate
{
    Point at;
    float score = 0.0f;
    bool dropped = false;
};

inline std::vector<Candidate> Candidates(World const& world, int side, Limits const& limits)
{
    std::vector<Candidate> out;
    for (float radius : HOLD_RADII)
        for (int i = 0; i < HOLD_BEARINGS; ++i)
        {
            float const angle = AnubarakPursuit::TWO_PI * static_cast<float>(i) / static_cast<float>(HOLD_BEARINGS);
            Point const at = {world.patch[side].x + radius * std::cos(angle),
                              world.patch[side].y + radius * std::sin(angle)};
            auto const nearer = [at](std::vector<Point> const& points, float reach)
            {
                return std::any_of(points.begin(), points.end(),
                                   [at, reach](Point const& point) { return Dist(at, point) < reach; });
            };
            if (Dist(at, world.centre) > world.floorRadius || nearer(world.patches, limits.patchClear) ||
                nearer(world.bosses, limits.bossClear))
                continue;

            float healer = 0.0f;
            for (Point const& point : world.healers)
                healer = std::max(healer, Dist(at, point));

            if (healer > limits.healerReach)
                continue;

            Point const stop = {at.x - std::cos(angle) * STOP_SHORT, at.y - std::sin(angle) * STOP_SHORT};
            float crowd = 0.0f;
            for (Point const& member : world.raid)
                crowd += Dist(stop, member) < CROWD_REACH ? 1.0f : 0.0f;

            out.push_back({at, -HEALER_FAR_COST * std::max(0.0f, healer - HEALER_FREE) - HEALER_COST * healer -
                                   CROWD_COST * crowd - WALK_COST * Dist(world.from[side], at)});
        }

    return out;
}

template <typename OnFloor>
bool PickHolds(World const& world, OnFloor&& onFloor, Point (&out)[2])
{
    for (float apart : APART)
        for (Limits const& limits : LIMITS)
        {
            std::vector<Candidate> sides[2] = {Candidates(world, 0, limits), Candidates(world, 1, limits)};
            for (;;)
            {
                Candidate* best[2] = {nullptr, nullptr};
                float bestScore = 0.0f;
                for (Candidate& a : sides[0])
                    for (Candidate& b : sides[1])
                    {
                        float const score = a.score + b.score;
                        if (a.dropped || b.dropped || Dist(a.at, b.at) < apart || (best[0] && score <= bestScore))
                            continue;

                        best[0] = &a;
                        best[1] = &b;
                        bestScore = score;
                    }

                if (!best[0])
                    break;

                bool good = true;
                for (Candidate* candidate : best)
                    if (!onFloor(candidate->at))
                    {
                        candidate->dropped = true;
                        good = false;
                    }

                if (!good)
                    continue;

                out[0] = best[0]->at;
                out[1] = best[1]->at;
                return true;
            }
        }

    return false;
}

template <typename OnFloor>
bool PickMeet(World const& world, int side, Point hold, OnFloor&& onFloor, Point& out)
{
    Point const patch = world.patch[side];
    float const from = std::atan2(world.from[side].y - patch.y, world.from[side].x - patch.x);
    float const turn =
        std::remainder(std::atan2(hold.y - patch.y, hold.x - patch.x) - from, AnubarakPursuit::TWO_PI);
    int const steps = std::max(1, static_cast<int>(std::ceil(std::abs(turn) / MEET_STEP)));
    for (int i = 0; i <= steps; ++i)
    {
        float const bearing = from + turn * static_cast<float>(i) / static_cast<float>(steps);
        Point const at = {patch.x + MEET_RADIUS * std::cos(bearing), patch.y + MEET_RADIUS * std::sin(bearing)};
        if (std::any_of(world.patches.begin(), world.patches.end(),
                        [&](Point const& other) { return SegmentDist(at, hold, other) < MEET_CLEAR; }) ||
            !onFloor(at))
            continue;

        out = at;
        return true;
    }

    return false;
}
}

#endif
