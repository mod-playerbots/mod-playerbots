/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCTWINVALKYRSOAKPLANNER_H
#define PLAYERBOTS_TOCTWINVALKYRSOAKPLANNER_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace TwinValkyrSoakPlanner
{
inline constexpr float TWIN_SOAK_THREAT = 8.0f;
inline constexpr float TWIN_SOAK_RING = 12.0f;
inline constexpr float TWIN_SOAK_LAST = 10.0f;
inline constexpr float TWIN_SOAK_BLAST_CLEAR = 7.0f;
inline constexpr float TWIN_SOAK_TRIGGER_REACH = 3.0f;
inline constexpr float TWIN_SOAK_OVERSHOOT = 0.5f;
inline constexpr float TWIN_SOAK_LEAD_S = 0.3f;
inline constexpr float TWIN_SOAK_HELD_SLACK = 1.5f;
inline constexpr float TWIN_SOAK_WALL_FIRST = 14.0f;
inline constexpr float TWIN_SOAK_WALL_LAST = 24.0f;
inline constexpr float TWIN_SOAK_WALL_STEP = 2.0f;

struct Point
{
    float x = 0.0f;
    float y = 0.0f;
};

struct Orb
{
    uint64_t id = 0;
    Point at;
    Point to;
    float speed = 0.0f;
};

struct Soaker
{
    uint64_t id = 0;
    Point at;
    float speed = 0.0f;
};

struct Job
{
    uint64_t soaker = 0;
    uint64_t orb = 0;
    Point spot;
};

struct Field
{
    Point stack;
    Point wall;
    std::vector<Orb> orbs;
    std::vector<Soaker> soakers;
    std::vector<Point> blockers;
    std::vector<Job> held;
};

inline float Distance(Point a, Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

struct Path
{
    Point from;
    float dx = 0.0f;
    float dy = 0.0f;
    float length = 0.0f;

    Point At(float along) const { return {from.x + dx * along, from.y + dy * along}; }
};

inline std::optional<Path> PathOf(Orb const& orb)
{
    float const length = Distance(orb.at, orb.to);
    if (orb.speed <= 0.0f || length <= 0.0f)
        return std::nullopt;

    return Path{orb.at, (orb.to.x - orb.at.x) / length, (orb.to.y - orb.at.y) / length, length};
}

inline float ClosestApproach(Path const& path, Point centre)
{
    float const along =
        std::clamp((centre.x - path.from.x) * path.dx + (centre.y - path.from.y) * path.dy, 0.0f, path.length);
    return Distance(path.At(along), centre);
}

inline std::optional<float> Entry(Path const& path, Point centre, float radius)
{
    float const ox = path.from.x - centre.x;
    float const oy = path.from.y - centre.y;
    float const c = ox * ox + oy * oy - radius * radius;
    if (c <= 0.0f)
        return std::nullopt;

    float const b = ox * path.dx + oy * path.dy;
    float const disc = b * b - c;
    if (disc < 0.0f)
        return std::nullopt;

    float const along = -b - std::sqrt(disc);
    if (along < 0.0f || along > path.length)
        return std::nullopt;

    return along;
}

struct Catch
{
    Point spot;
    float orbSeconds = 0.0f;
};

inline float SegmentGap(Point point, Point from, Point to)
{
    float const dx = to.x - from.x;
    float const dy = to.y - from.y;
    float const span = dx * dx + dy * dy;
    float const part =
        span > 0.0f ? std::clamp(((point.x - from.x) * dx + (point.y - from.y) * dy) / span, 0.0f, 1.0f) : 0.0f;
    return Distance(point, {from.x + dx * part, from.y + dy * part});
}

inline bool ClearOfBlockers(Path const& path, float along, std::vector<Point> const& blockers)
{
    Point const first = path.At(std::max(along - TWIN_SOAK_TRIGGER_REACH, 0.0f));
    Point const last = path.At(std::min(along + TWIN_SOAK_OVERSHOOT, path.length));
    return std::none_of(blockers.begin(), blockers.end(), [&](Point blocker)
                        { return SegmentGap(blocker, first, last) < TWIN_SOAK_BLAST_CLEAR; });
}

inline bool WallSide(Field const& field, Point spot)
{
    return (spot.x - field.stack.x) * field.wall.x + (spot.y - field.stack.y) * field.wall.y > 0.0f;
}

inline std::vector<Catch> CatchesOf(Orb const& orb, Field const& field)
{
    std::vector<Catch> catches;
    std::optional<Path> const path = PathOf(orb);
    if (!path || ClosestApproach(*path, field.stack) > TWIN_SOAK_THREAT)
        return catches;

    auto const consider = [&](float radius, bool wallOnly)
    {
        std::optional<float> const along = Entry(*path, field.stack, radius);
        if (!along)
            return;

        Point const spot = path->At(*along);
        if ((!wallOnly || WallSide(field, spot)) && ClearOfBlockers(*path, *along, field.blockers))
            catches.push_back({spot, *along / orb.speed});
    };

    for (float radius : {TWIN_SOAK_RING, TWIN_SOAK_LAST})
        consider(radius, false);

    for (float radius = TWIN_SOAK_WALL_FIRST; radius <= TWIN_SOAK_WALL_LAST; radius += TWIN_SOAK_WALL_STEP)
        consider(radius, true);

    return catches;
}

inline std::optional<Point> Reachable(Soaker const& soaker, std::vector<Catch> const& catches, bool held)
{
    for (Catch const& option : catches)
    {
        float const distance = Distance(soaker.at, option.spot);
        if (held && distance <= TWIN_SOAK_HELD_SLACK)
            return option.spot;

        if (soaker.speed > 0.0f && distance / soaker.speed + TWIN_SOAK_LEAD_S <= option.orbSeconds)
            return option.spot;
    }

    return std::nullopt;
}

inline std::vector<Job> Plan(Field const& field)
{
    std::vector<Job> jobs;
    std::vector<uint64_t> busy;
    std::vector<uint64_t> taken;

    auto const findOrb = [&field](uint64_t id) -> Orb const*
    {
        auto const found =
            std::find_if(field.orbs.begin(), field.orbs.end(), [id](Orb const& orb) { return orb.id == id; });
        return found != field.orbs.end() ? &*found : nullptr;
    };
    auto const findSoaker = [&field](uint64_t id) -> Soaker const*
    {
        auto const found = std::find_if(field.soakers.begin(), field.soakers.end(),
                                        [id](Soaker const& soaker) { return soaker.id == id; });
        return found != field.soakers.end() ? &*found : nullptr;
    };
    auto const contains = [](std::vector<uint64_t> const& ids, uint64_t id)
    { return std::find(ids.begin(), ids.end(), id) != ids.end(); };

    for (Job const& held : field.held)
    {
        Orb const* orb = findOrb(held.orb);
        Soaker const* soaker = findSoaker(held.soaker);
        if (!orb || !soaker || contains(busy, soaker->id) || contains(taken, orb->id))
            continue;

        if (std::optional<Point> const spot = Reachable(*soaker, CatchesOf(*orb, field), true))
        {
            jobs.push_back({soaker->id, orb->id, *spot});
            busy.push_back(soaker->id);
            taken.push_back(orb->id);
        }
    }

    struct Pending
    {
        Orb const* orb;
        std::vector<Catch> catches;
    };

    std::vector<Pending> pending;
    for (Orb const& orb : field.orbs)
    {
        if (contains(taken, orb.id))
            continue;

        std::vector<Catch> catches = CatchesOf(orb, field);
        if (!catches.empty())
            pending.push_back({&orb, std::move(catches)});
    }

    std::sort(pending.begin(), pending.end(), [](Pending const& lhs, Pending const& rhs)
              { return lhs.catches.front().orbSeconds < rhs.catches.front().orbSeconds; });

    for (Pending const& next : pending)
    {
        Soaker const* best = nullptr;
        Point bestSpot;
        float bestSeconds = 0.0f;
        for (Soaker const& soaker : field.soakers)
        {
            if (contains(busy, soaker.id))
                continue;

            std::optional<Point> const spot = Reachable(soaker, next.catches, false);
            if (!spot)
                continue;

            float const seconds = Distance(soaker.at, *spot) / soaker.speed;
            if (!best || seconds < bestSeconds)
            {
                best = &soaker;
                bestSpot = *spot;
                bestSeconds = seconds;
            }
        }

        if (!best)
            continue;

        jobs.push_back({best->id, next.orb->id, bestSpot});
        busy.push_back(best->id);
    }

    return jobs;
}
}

#endif
