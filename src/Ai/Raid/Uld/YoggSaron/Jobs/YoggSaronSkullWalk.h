/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_ULDYOGGSARONSKULLWALK_H
#define PLAYERBOTS_RAID_ULDYOGGSARONSKULLWALK_H

#include <algorithm>
#include <cmath>
#include <optional>
#include <tuple>
#include <vector>

namespace YoggSaronSkullWalk
{
inline constexpr float PI = 3.14159265f;
inline constexpr float GAZE_RANGE = 30.0f;
inline constexpr float LOOK_AHEAD_YD = 14.0f;
inline constexpr float SAMPLE_YD = 1.75f;
inline constexpr unsigned HEADINGS = 24;

struct Point
{
    float x = 0.0f;
    float y = 0.0f;
};

struct Plan
{
    float heading = 0.0f;
    unsigned seen = 0;
    unsigned before = 0;
};

inline float Gap(float a, float b)
{
    float const turn = std::fmod(std::fabs(a - b), 2.0f * PI);
    return turn > PI ? 2.0f * PI - turn : turn;
}

inline std::vector<Point> Samples(std::vector<Point> const& path)
{
    std::vector<Point> samples;
    float walked = 0.0f;
    float next = 0.0f;
    for (size_t leg = 1; leg < path.size(); ++leg)
    {
        Point const& from = path[leg - 1];
        Point const& to = path[leg];
        float const length = std::hypot(to.x - from.x, to.y - from.y);
        for (; next <= std::min(walked + length, LOOK_AHEAD_YD); next += SAMPLE_YD)
        {
            float const share = length > 0.0f ? (next - walked) / length : 0.0f;
            samples.push_back({from.x + (to.x - from.x) * share, from.y + (to.y - from.y) * share});
        }

        walked += length;
    }

    return samples;
}

inline bool Sees(Point const& at, float heading, Point const& skull)
{
    float const dx = skull.x - at.x;
    float const dy = skull.y - at.y;
    return std::hypot(dx, dy) <= GAZE_RANGE && Gap(std::atan2(dy, dx), heading) <= PI / 2.0f;
}

inline unsigned Seen(std::vector<Point> const& skulls, std::vector<Point> const& samples, float heading)
{
    unsigned seen = 0;
    for (Point const& at : samples)
        for (Point const& skull : skulls)
            if (Sees(at, heading, skull))
                ++seen;

    return seen;
}

inline std::optional<Plan> Best(std::vector<Point> const& skulls, std::vector<Point> const& path, float facing,
                                std::optional<float> target)
{
    std::vector<Point> const samples = Samples(path);
    if (samples.empty())
        return std::nullopt;

    unsigned const before = Seen(skulls, samples, facing);
    auto const rank = [&](float heading)
    {
        return std::make_tuple(Seen(skulls, samples, heading), target && Gap(heading, *target) > PI / 2.0f,
                               Gap(heading, facing));
    };

    Plan plan{facing, before, before};
    auto best = rank(facing);
    for (unsigned step = 0; step < HEADINGS; ++step)
    {
        float const heading = 2.0f * PI * static_cast<float>(step) / static_cast<float>(HEADINGS);
        auto const candidate = rank(heading);
        if (candidate < best)
        {
            best = candidate;
            plan.heading = heading;
            plan.seen = std::get<0>(candidate);
        }
    }

    return plan.seen < before ? std::optional<Plan>(plan) : std::nullopt;
}
}

#endif
