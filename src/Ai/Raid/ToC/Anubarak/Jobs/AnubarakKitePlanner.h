/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_TOCANUBARAKKITEPLANNER_H
#define PLAYERBOTS_RAID_TOCANUBARAKKITEPLANNER_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "AnubarakPursuit.h"

namespace AnubarakKitePlanner
{
using AnubarakPursuit::DEG_TO_RAD;
using AnubarakPursuit::Dist;
using AnubarakPursuit::Pace;
using AnubarakPursuit::PatchMove;
using AnubarakPursuit::Point;
using AnubarakPursuit::Spike;
using AnubarakPursuit::TICK_S;

enum class Ending : uint8_t
{
    None,
    Patch,
    PatchHand,
    Hand,
    Own
};

enum class Hazard : uint8_t
{
    None,
    Tank,
    Kite,
    Raid,
    Catch
};

enum class Shape : uint8_t
{
    Ring,
    Arc,
    Held,
    Motion
};

struct Patch
{
    Point pos;
    bool tank = false;
    bool usable = false;
    bool falling = false;
    uint64_t id = 0;
};

struct HandOffer
{
    uint64_t id = 0;
    Point pos;
    bool self = false;
    bool spare = true;
};

struct KiteWorld
{
    Point kiter;
    Pace pace;
    float readyBoostSpeed = 0.0f;
    float readyBoostS = 0.0f;
    Spike spike;
    float lifeS = 60.0f;
    std::vector<Patch> patches;
    bool gather = false;
    Point gatherPos;
    std::vector<Point> bystanders;
    float slowFactor = 0.2f;
    float catchFromS = 0.0f;
    float handLeftS = 0.0f;
    std::vector<HandOffer> hands;
    int spareHands = 0;
    int patchBudget = 0;
    bool reservePatch = false;
    bool own = false;
    bool ownAfterHand = true;
    bool heroic = true;
    bool teleport = false;
    Point circle;
};

struct Rules
{
    Point centre = {745.0f, 135.0f};
    float floorRadius = 45.0f;
    float ring = 40.0f;
    float rim = 45.0f;
    int headings = 16;
    float arcStraightS = 1.5f;
    std::array<float, 7> arcTurns = {-40.0f, -24.0f, -12.0f, 0.0f, 12.0f, 24.0f, 40.0f};
    float horizonS = 25.0f;
    float maxHorizonS = 30.0f;
    float patchReach = 11.5f;
    float tankMargin = 1.5f;
    float fallingReach = 10.5f;
    float impaleReach = 7.5f;
    float slowReach = 7.5f;
    float edgeRadius = 8.5f;
    float edgeRunOn = 15.0f;
    float gatherClearance = 20.0f;
    float bystanderClearance = 10.0f;
    float startSlack = 0.5f;
    std::array<float, 3> testS = {1.5f, 0.8f, 0.4f};
    int endingShapes = 6;
    int nearShapes = 3;
    float patchNear = 15.0f;
    float earlyPatchS = 12.0f;
    float patchWindowS = 15.0f;
    float edgeWindowS = 6.0f;
    float turnStepS = 1.0f;
    float handLeadS = 1.0f;
    float ownLeadS = 0.6f;
    float handS = 10.0f;
    float handMarginS = 1.0f;
    float catchMargin = 1.0f;
    float postCatchS = 3.0f;
    float handRange = 30.0f;
    float paladinSpeed = 7.0f;
    float idleS = 4.0f;
    float holdS = 1.6f;
    float freshS = 15.0f;
    float fastS = 6.0f;
    float boostRange = 15.0f;
    float ownLateS = 6.0f;
    float costOwn = 1.0f;
    float costOwnMid = 3.0f;
    float costPatch = 2.0f;
    float costReservedPatch = 8.0f;
    float costHand = 2.0f;
    float costLastHand = 3.0f;
    float costNormalPatch = 0.5f;
    float hazardBandS = 1.0f;
    float uncoveredBandS = 1.0f;
    float endBandS = 1.0f;
    float gatherBand = 5.0f;
    float marginCap = 20.0f;
    float marginBand = 1.0f;
    float keepEndS = 1.0f;
    float turnWaitDegrees = 90.0f;
    float turnWaitS = 1.0f;
    float teleportRange = 38.0f;
    float teleportGain = 15.0f;
    float teleportRing = 36.0f;
    std::array<float, 5> teleportHeadings = {0.0f, 45.0f, -45.0f, 90.0f, -90.0f};
    std::array<float, 3> teleportArcTurns = {-24.0f, 0.0f, 24.0f};
    int teleportShapes = 2;
};

struct Candidate
{
    Shape shape = Shape::Ring;
    float headingDeg = 0.0f;
    float radius = 0.0f;
    float turn = 0.0f;
    Ending ending = Ending::None;
    int patch = -1;
    PatchMove move = PatchMove::In;
    int turnTick = -1;
    int boostTick = -1;
    int teleportTick = -1;
    bool hand = false;
    bool own = false;
    std::vector<Point> track;
};

struct Outcome
{
    Ending ending = Ending::None;
    bool kitePatch = false;
    bool lastHand = false;
    float endS = 0.0f;
    float tankS = -1.0f;
    float tankNearS = -1.0f;
    float kiteS = -1.0f;
    float raidS = -1.0f;
    bool caught = false;
    float uncoveredS = 0.0f;
    float cost = 0.0f;
    float margin = 0.0f;
    Point endPoint;
    float endGather = -1.0f;
    float catchS = -1.0f;
    Point catchPoint;
    float handS = -1.0f;
    uint64_t handId = 0;
    float ownS = -1.0f;
    float turnS = -1.0f;
    float boostS = -1.0f;
    float teleportS = -1.0f;
};

struct Plan
{
    bool valid = false;
    bool kept = false;
    int judged = 0;
    Candidate candidate;
    Outcome outcome;
};

namespace Detail
{
inline Point Lerp(Point a, Point b, float f) { return {a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f}; }

inline Point OnFloor(Point p, Rules const& r)
{
    float const d = Dist(p, r.centre);
    if (d <= r.floorRadius)
        return p;

    return Lerp(r.centre, p, r.floorRadius / d);
}

inline float SlowAt(Point at, KiteWorld const& w, Rules const& r)
{
    if (w.slowFactor >= 1.0f)
        return 1.0f;

    for (Patch const& patch : w.patches)
        if (!patch.falling && Dist(at, patch.pos) < r.slowReach)
            return w.slowFactor;

    return 1.0f;
}

inline int Ticks(KiteWorld const& w, Rules const& r)
{
    float const span = w.lifeS <= r.maxHorizonS ? std::max(w.lifeS, TICK_S) : r.horizonS;
    return static_cast<int>(std::ceil(span / TICK_S - 0.001f));
}

inline Pace CandidatePace(KiteWorld const& w, int boostTick)
{
    if (boostTick < 0)
        return w.pace;

    return Pace(w.pace.speed, w.readyBoostSpeed, w.readyBoostS, static_cast<float>(boostTick) * TICK_S);
}

template <typename Step>
void Walk(std::vector<Point>& track, int ticks, Pace const& pace, KiteWorld const& w, Rules const& r, Step&& step)
{
    track.reserve(static_cast<size_t>(ticks) + 1);
    Point at = track.back();
    for (int i = static_cast<int>(track.size()) - 1; i < ticks; ++i)
    {
        float const t = static_cast<float>(i) * TICK_S;
        float const length = pace.SpeedAt(t) * TICK_S * SlowAt(at, w, r);
        at = OnFloor(step(at, length, t), r);
        track.push_back(at);
    }
}

inline Point AtLength(AnubarakPursuit::KiterPath const& path, float s)
{
    if (s <= path.straight || path.radius <= 0.0f)
        return {path.start.x + path.dir.x * s, path.start.y + path.dir.y * s};

    Point const hit = {path.start.x + path.dir.x * path.straight, path.start.y + path.dir.y * path.straight};
    float const angle =
        std::atan2(hit.y - path.centre.y, hit.x - path.centre.x) + path.turn * (s - path.straight) / path.radius;
    return {path.centre.x + path.radius * std::cos(angle), path.centre.y + path.radius * std::sin(angle)};
}

struct ArcStep
{
    Point heading;
    float turnDeg = 0.0f;
    float straightS = 0.0f;
    Rules const* rules = nullptr;

    Point operator()(Point at, float length, float t)
    {
        if (t >= straightS && turnDeg != 0.0f)
        {
            float const w = turnDeg * DEG_TO_RAD * TICK_S;
            float const c = std::cos(w);
            float const s = std::sin(w);
            heading = {heading.x * c - heading.y * s, heading.x * s + heading.y * c};
        }

        Point next = {at.x + heading.x * length, at.y + heading.y * length};
        Point const centre = rules->centre;
        float const out = Dist(at, centre);
        if (Dist(next, centre) <= rules->floorRadius || out < 0.01f)
            return next;

        Point const u = {(at.x - centre.x) / out, (at.y - centre.y) / out};
        Point const ccw = {-u.y, u.x};
        Point const cw = {u.y, -u.x};
        if (turnDeg > 0.0f)
            heading = ccw;
        else if (turnDeg < 0.0f)
            heading = cw;
        else
            heading = ccw.x * heading.x + ccw.y * heading.y >= cw.x * heading.x + cw.y * heading.y ? ccw : cw;

        return {at.x + heading.x * length, at.y + heading.y * length};
    }
};

struct LegStep
{
    std::vector<Point> const* legs = nullptr;
    size_t next = 0;

    Point operator()(Point at, float length, float)
    {
        while (next < legs->size() && length > 0.0f)
        {
            Point const to = (*legs)[next];
            float const d = Dist(at, to);
            if (length < d)
                return Lerp(at, to, length / d);

            length -= d;
            at = to;
            ++next;
        }

        return at;
    }
};

inline float Band(float value, float band) { return std::floor(value / band); }

struct Watch
{
    std::vector<float> reach;
    std::vector<float> tankNeed;
    std::vector<uint8_t> startInside;
    int graceTicks = 0;
    float gatherNeed = 0.0f;
    std::vector<float> bystanderNeed;
};

inline Watch MakeWatch(KiteWorld const& w, Rules const& r)
{
    Watch watch;
    for (Patch const& patch : w.patches)
    {
        float const reach = patch.falling ? r.fallingReach : r.patchReach;
        float const from = Dist(w.spike.pos, patch.pos);
        watch.reach.push_back(reach);
        watch.tankNeed.push_back(patch.tank ? std::min(reach + r.tankMargin, from - r.startSlack) : 0.0f);
        watch.startInside.push_back(from <= reach ? 1 : 0);
    }

    int const step = std::clamp(w.spike.step, 0, AnubarakPursuit::LAST_STEP);
    watch.graceTicks = static_cast<int>(std::ceil(r.testS[static_cast<size_t>(step)] / TICK_S - 0.001f));
    if (w.gather)
        watch.gatherNeed = std::min(r.gatherClearance, Dist(w.spike.pos, w.gatherPos) - r.startSlack);

    for (Point const& player : w.bystanders)
        watch.bystanderNeed.push_back(std::min(r.bystanderClearance, Dist(w.spike.pos, player) - r.startSlack));

    return watch;
}

struct Run
{
    std::vector<Spike> spikes;
    int failTick = -1;
    int failPatch = -1;
    bool failPlanned = false;
    int tankNearTick = -1;
    int raidTick = -1;
    std::vector<int> leftTick;
    std::vector<float> margin;
};

inline bool ChaseOne(Run& run, std::vector<Point> const& track, int i, int planned, int turnTick, KiteWorld const& w,
                     Rules const& r, Watch const& watch)
{
    Spike spike = run.spikes.back();
    AnubarakPursuit::ChaseTick(spike, track[static_cast<size_t>(i)], static_cast<float>(i) * TICK_S);
    int const tick = i + 1;
    run.spikes.push_back(spike);

    float margin = std::min(run.margin.back(), r.marginCap);
    for (size_t k = 0; k < w.patches.size(); ++k)
    {
        float const d = Dist(spike.pos, w.patches[k].pos);
        bool const inside = d <= watch.reach[k];
        if (static_cast<int>(k) != planned || tick < turnTick)
            margin = std::min(margin, d - watch.reach[k]);

        if (watch.startInside[k] && !inside && run.leftTick[k] < 0)
            run.leftTick[k] = tick;

        if (run.tankNearTick < 0 && d < watch.tankNeed[k])
            run.tankNearTick = tick;

        bool const counts = !watch.startInside[k] || run.leftTick[k] >= 0 || tick >= watch.graceTicks;
        if (inside && counts && run.failTick < 0)
        {
            run.failTick = tick;
            run.failPatch = static_cast<int>(k);
            run.failPlanned = static_cast<int>(k) == planned && tick >= turnTick;
        }
    }

    if (w.gather)
    {
        float const d = Dist(spike.pos, w.gatherPos);
        margin = std::min(margin, d - r.gatherClearance);
        if (run.raidTick < 0 && d < watch.gatherNeed)
            run.raidTick = tick;
    }

    for (size_t k = 0; run.raidTick < 0 && k < w.bystanders.size(); ++k)
        if (Dist(spike.pos, w.bystanders[k]) < watch.bystanderNeed[k])
            run.raidTick = tick;

    run.margin.push_back(margin);
    return run.failTick < 0;
}

inline void Chase(Run& run, std::vector<Point> const& track, int from, int ticks, int planned, int turnTick,
                  KiteWorld const& w, Rules const& r, Watch const& watch)
{
    for (int i = from; i < ticks && ChaseOne(run, track, i, planned, turnTick, w, r, watch); ++i)
    {
    }
}

inline Run StartRun(KiteWorld const& w, Rules const& r)
{
    Run run;
    run.spikes.push_back(w.spike);
    run.leftTick.assign(w.patches.size(), -1);
    run.margin.push_back(r.marginCap);
    return run;
}

inline int ToTick(float s) { return static_cast<int>(std::lround(s / TICK_S)); }

struct CatchWindow
{
    int from = 0;
    int handTo = -1;
    int skipFrom = -1;
    int skipTo = -2;

    bool Counts(int tick) const { return tick >= from && tick > handTo && (tick < skipFrom || tick > skipTo); }
};

inline CatchWindow MakeCatchWindow(KiteWorld const& w, Rules const& r)
{
    CatchWindow window;
    window.from = static_cast<int>(std::ceil(w.catchFromS / TICK_S - 0.001f));
    if (w.handLeftS > r.handMarginS)
        window.handTo = ToTick(w.handLeftS - r.handMarginS);

    return window;
}

inline void PlanHand(CatchWindow& window, int land, Rules const& r)
{
    window.skipFrom = land;
    window.skipTo = land + ToTick(r.handS - r.handMarginS);
}

inline bool Caught(Point spike, Point kiter, Rules const& r)
{
    return Dist(spike, kiter) <= r.impaleReach + r.catchMargin;
}

inline bool FailCountsAfterCatch(Run const& run, int catchTick, Spike const& atCatch, Rules const& r)
{
    int const late = run.failTick - catchTick;
    int const step = std::clamp(atCatch.step, 0, AnubarakPursuit::LAST_STEP);
    return late <= ToTick(r.postCatchS) && (!run.failPlanned || late < ToTick(r.testS[static_cast<size_t>(step)]));
}

inline int FirstCatch(Run const& run, std::vector<Point> const& track, int from, int last, CatchWindow const& window,
                      Rules const& r)
{
    for (int i = std::max(from, 0); i < last && i < static_cast<int>(run.spikes.size()); ++i)
        if (window.Counts(i) && Caught(run.spikes[static_cast<size_t>(i)].pos, track[static_cast<size_t>(i)], r))
            return i;

    return -1;
}

inline float SpikeAgeS(Spike const& spike)
{
    float const step = AnubarakPursuit::STEP_S;
    if (spike.step >= AnubarakPursuit::LAST_STEP)
        return step * static_cast<float>(AnubarakPursuit::LAST_STEP);

    return std::max(0.0f, step * static_cast<float>(spike.step + 1) - spike.nextStepS);
}

inline float Uncovered(float restS, bool fast, int patches, int hands, Rules const& r)
{
    if (restS <= 0.0f)
        return 0.0f;

    float const cover = (fast ? r.fastS : r.freshS) +
                        static_cast<float>(std::max(patches, 0)) * (r.idleS + r.holdS + r.freshS) +
                        static_cast<float>(std::max(hands, 0)) * r.handS;
    return std::max(0.0f, restS - cover);
}

inline float PatchCost(KiteWorld const& w, Rules const& r)
{
    if (w.heroic)
        return w.reservePatch ? r.costReservedPatch : r.costPatch;

    return r.costNormalPatch;
}

inline HandOffer const* HandFor(KiteWorld const& w, Rules const& r, std::vector<Point> const& track, int land)
{
    Point const at = track[static_cast<size_t>(std::clamp(land, 0, static_cast<int>(track.size()) - 1))];
    for (HandOffer const& offer : w.hands)
    {
        float const earliest =
            offer.self ? 0.0f : std::max(0.0f, (Dist(offer.pos, at) - r.handRange) / r.paladinSpeed);
        if (earliest <= static_cast<float>(land) * TICK_S + 0.001f)
            return &offer;
    }

    return nullptr;
}

struct RunEnd
{
    int endTick = 0;
    Point endPoint;
    float margin = 0.0f;
    int tankNearTick = -1;
    int raidTick = -1;
    int failTick = -1;
    int failPatch = -1;
    bool planned = false;
    bool caught = false;
    bool handUsed = false;
    bool handSpare = false;
    bool ownUsed = false;
    int boostTick = -1;
    int teleportTick = -1;
    Spike spike;
};

inline Point Toward(Point from, Point to)
{
    float const d = Dist(from, to);
    return d > 0.001f ? Point{(to.x - from.x) / d, (to.y - from.y) / d} : Point{0.0f, 0.0f};
}

inline float RunLength(Spike spike, float t, float leftS)
{
    float length = 0.0f;
    while (leftS > 0.0f)
    {
        float const span =
            spike.step < AnubarakPursuit::LAST_STEP ? std::clamp(spike.nextStepS - t, 0.0f, leftS) : leftS;
        length += spike.speed * span;
        leftS -= span;
        t += span;
        if (leftS > 0.0f && spike.step < AnubarakPursuit::LAST_STEP)
        {
            ++spike.step;
            spike.speed = AnubarakPursuit::SPEEDS[spike.step];
            spike.nextStepS += AnubarakPursuit::STEP_S;
        }
    }

    return length;
}

inline bool HandedOnToGather(Outcome const& out, RunEnd const& end, KiteWorld const& w, Rules const& r)
{
    float const leftS = w.lifeS - out.endS;
    float const full = Dist(end.spike.pos, w.gatherPos);
    return leftS > 0.0f &&
           (full <= r.gatherClearance || RunLength(end.spike, out.endS, leftS) >= full - r.gatherClearance);
}

inline bool OutrunsKiter(Spike const& spike, Point at, int tick, int boostTick, KiteWorld const& w, Rules const& r)
{
    float const t = static_cast<float>(tick) * TICK_S;
    return spike.speed > CandidatePace(w, boostTick).SpeedAt(t) * SlowAt(at, w, r);
}

inline void NextLeg(Outcome& out, RunEnd const& end, KiteWorld const& w, Rules const& r)
{
    bool const spent = end.failTick >= 0;
    auto const passes = [&](Point from, Point to)
    {
        for (size_t k = 0; k < w.patches.size(); ++k)
        {
            Patch const& patch = w.patches[k];
            if ((spent && static_cast<int>(k) == end.failPatch) || (!patch.tank && !patch.usable) ||
                AnubarakPursuit::SegmentDist(from, to, patch.pos) > r.patchReach)
                continue;

            float& hazard = patch.tank ? out.tankS : out.kiteS;
            if (hazard < 0.0f)
                hazard = out.endS;
        }
    };

    Spike spike = end.spike;
    float t = out.endS;
    float leftS = w.lifeS - out.endS;
    if (spent)
    {
        t = 0.0f;
        leftS = w.lifeS - static_cast<float>(end.failTick) * TICK_S - r.idleS - r.holdS;
        spike = Spike();
        spike.nextStepS = AnubarakPursuit::STEP_S - r.holdS;
        spike.pos = end.spike.pos;
    }

    if (leftS <= 0.0f)
        return;

    float const full = Dist(spike.pos, w.gatherPos);
    if (full < 0.01f)
        return;

    passes(spike.pos, Lerp(spike.pos, w.gatherPos, std::min(1.0f, RunLength(spike, t, leftS) / full)));
}

inline void Finish(Outcome& out, RunEnd const& end, KiteWorld const& w, Rules const& r)
{
    bool const open = !end.caught && !end.ownUsed && end.failTick < 0 && end.endTick >= Ticks(w, r);
    out.caught = end.caught || (open && w.lifeS > static_cast<float>(end.endTick) * TICK_S + TICK_S);
    out.endS = static_cast<float>(end.endTick) * TICK_S;
    out.endPoint = end.endPoint;
    out.margin = end.margin;
    if (end.raidTick >= 0 && end.raidTick <= end.endTick)
        out.raidS = static_cast<float>(end.raidTick) * TICK_S;

    if (end.tankNearTick >= 0 && end.tankNearTick <= end.endTick)
        out.tankNearS = static_cast<float>(end.tankNearTick) * TICK_S;

    bool const spent = end.failTick >= 0;
    bool const failed = spent && !end.caught;
    bool const planned = failed && end.planned;
    if (spent)
    {
        float const s = static_cast<float>(end.failTick) * TICK_S;
        bool const tank = w.patches[static_cast<size_t>(end.failPatch)].tank;
        if (tank && !planned)
            out.tankS = s;
        else if (!tank && (!end.planned || (w.heroic && SpikeAgeS(w.spike) + s < r.earlyPatchS)))
            out.kiteS = s;
    }

    out.ending = planned        ? (end.handUsed ? Ending::PatchHand : Ending::Patch)
                 : end.ownUsed  ? Ending::Own
                 : end.handUsed ? Ending::Hand
                                : Ending::None;
    out.kitePatch = planned && w.heroic && !w.patches[static_cast<size_t>(end.failPatch)].tank;

    int patchesLeft = w.patchBudget;
    if (spent && w.patches[static_cast<size_t>(end.failPatch)].usable)
        --patchesLeft;

    float restS = w.lifeS - out.endS;
    bool fast = true;
    if (failed)
    {
        restS -= r.idleS + r.holdS;
        fast = false;
    }

    out.uncoveredS = Uncovered(restS, fast, patchesLeft, w.spareHands - (end.handSpare ? 1 : 0), r);
    if (planned)
        out.cost += PatchCost(w, r);

    if (end.handUsed)
        out.cost += end.handSpare ? r.costHand : r.costLastHand;

    out.lastHand = end.handUsed && !end.handSpare;

    if (end.ownUsed)
        out.cost += w.lifeS - out.endS <= r.ownLateS ? r.costOwn : r.costOwnMid;

    if (end.boostTick >= 0 && end.boostTick <= end.endTick)
        out.boostS = static_cast<float>(end.boostTick) * TICK_S;

    if (end.teleportTick >= 0 && end.teleportTick <= end.endTick)
        out.teleportS = static_cast<float>(end.teleportTick) * TICK_S;

    if (w.heroic && w.gather && !spent && (end.ownUsed || out.caught) && HandedOnToGather(out, end, w, r))
        out.raidS = 0.0f;

    if (w.heroic && w.gather && (spent || end.ownUsed || out.caught))
        NextLeg(out, end, w, r);

    if (w.gather && (end.ownUsed || out.caught))
        out.endGather = Dist(out.endPoint, w.gatherPos);
}

inline Outcome Score(std::vector<Point> const& track, int turnTick, int boostTick, bool hand, bool own,
                     Run const& run, KiteWorld const& w, Rules const& r, int teleportTick = -1)
{
    Outcome out;
    out.turnS = turnTick >= 0 ? static_cast<float>(turnTick) * TICK_S : -1.0f;
    int const last = run.failTick >= 0 ? run.failTick : static_cast<int>(run.spikes.size()) - 1;
    int const scanTo = run.failTick >= 0 ? run.failTick : last + 1;
    CatchWindow window = MakeCatchWindow(w, r);
    int catchTick = FirstCatch(run, track, 0, scanTo, window, r);
    out.catchS = catchTick >= 0 ? static_cast<float>(catchTick) * TICK_S : -1.0f;
    if (catchTick >= 0)
        out.catchPoint = track[static_cast<size_t>(catchTick)];

    auto const outruns = [&](int tick)
    {
        return OutrunsKiter(run.spikes[static_cast<size_t>(tick)], track[static_cast<size_t>(tick)], tick, boostTick,
                            w, r);
    };

    RunEnd end;
    if (hand && catchTick >= 0 && w.handLeftS <= 0.0f && outruns(catchTick))
    {
        int const land = std::max(catchTick - ToTick(r.handLeadS), 0);
        if (HandOffer const* offer = HandFor(w, r, track, land))
        {
            end.handUsed = true;
            end.handSpare = offer->spare;
            out.handS = static_cast<float>(land) * TICK_S;
            out.handId = offer->id;
            PlanHand(window, land, r);
            catchTick = FirstCatch(run, track, land, scanTo, window, r);
        }
    }

    end.endTick = last;
    if (catchTick >= 0)
    {
        end.endTick = catchTick;
        if (own && w.own && (!end.handUsed || w.ownAfterHand) && outruns(catchTick))
        {
            end.ownUsed = true;
            end.endTick = std::max(catchTick - ToTick(r.ownLeadS), 0);
            out.ownS = static_cast<float>(end.endTick) * TICK_S;
        }
        else
            end.caught = true;
    }

    if (run.failTick >= 0 &&
        (catchTick < 0 ||
         (end.caught && FailCountsAfterCatch(run, catchTick, run.spikes[static_cast<size_t>(catchTick)], r))))
    {
        end.failTick = run.failTick;
        end.failPatch = run.failPatch;
        end.planned = run.failPlanned;
    }

    end.endPoint = track[static_cast<size_t>(end.endTick)];
    end.margin = run.margin[static_cast<size_t>(end.endTick)];
    end.tankNearTick = run.tankNearTick;
    end.raidTick = run.raidTick;
    end.boostTick = boostTick;
    end.teleportTick = teleportTick;
    size_t const spikeTick = static_cast<size_t>(end.failTick >= 0 ? end.failTick : end.endTick);
    end.spike = run.spikes[spikeTick];

    Finish(out, end, w, r);
    return out;
}

inline constexpr size_t HEADING_TICKS = 10;

inline Point Heading(std::vector<Point> const& track)
{
    Point const from = track.front();
    Point const to = track[std::min<size_t>(HEADING_TICKS, track.size() - 1)];
    float const d = Dist(from, to);
    return d > 0.5f ? Point{(to.x - from.x) / d, (to.y - from.y) / d} : Point{0.0f, 0.0f};
}

inline float TurnDegrees(Point a, Point b)
{
    if ((a.x == 0.0f && a.y == 0.0f) || (b.x == 0.0f && b.y == 0.0f))
        return 0.0f;

    return std::acos(std::clamp(a.x * b.x + a.y * b.y, -1.0f, 1.0f)) / DEG_TO_RAD;
}
}

inline int Compare(Outcome const& a, Outcome const& b, Rules const& r, int rows = 9)
{
    auto const hazard = [&r](float x, float y)
    {
        if ((x >= 0.0f) != (y >= 0.0f))
            return x >= 0.0f ? 1 : -1;

        if (x < 0.0f)
            return 0;

        float const bx = Detail::Band(x, r.hazardBandS);
        float const by = Detail::Band(y, r.hazardBandS);
        return bx == by ? 0 : (bx > by ? -1 : 1);
    };

    if (int const c = hazard(a.tankS, b.tankS))
        return c;

    if (int const c = hazard(a.kiteS, b.kiteS))
        return c;

    if (int const c = hazard(a.raidS, b.raidS))
        return c;

    if (int const c = hazard(a.tankNearS, b.tankNearS))
        return c;

    if (a.caught != b.caught)
        return a.caught ? 1 : -1;

    auto const uncovered = [&r](float s) { return s <= 0.0f ? -1.0f : Detail::Band(s, r.uncoveredBandS); };
    if (uncovered(a.uncoveredS) != uncovered(b.uncoveredS))
        return uncovered(a.uncoveredS) < uncovered(b.uncoveredS) ? -1 : 1;

    if (rows <= 5)
        return 0;

    float const endA = Detail::Band(a.endS, r.endBandS);
    float const endB = Detail::Band(b.endS, r.endBandS);
    bool const bothKite = a.kitePatch && b.kitePatch && !a.lastHand && !b.lastHand;
    if (bothKite && endA != endB)
        return endA > endB ? -1 : 1;

    if (std::fabs(a.cost - b.cost) > 0.01f)
        return a.cost < b.cost ? -1 : 1;

    if (rows <= 6)
        return 0;

    if (endA != endB)
        return endA > endB ? -1 : 1;

    if ((a.boostS >= 0.0f) != (b.boostS >= 0.0f))
        return a.boostS < 0.0f ? -1 : 1;

    if ((a.teleportS >= 0.0f) != (b.teleportS >= 0.0f))
        return a.teleportS < 0.0f ? -1 : 1;

    if (a.endGather >= 0.0f && b.endGather >= 0.0f)
    {
        float const ga = Detail::Band(a.endGather, r.gatherBand);
        float const gb = Detail::Band(b.endGather, r.gatherBand);
        if (ga != gb)
            return ga > gb ? -1 : 1;
    }

    float const ma = Detail::Band(std::min(a.margin, r.marginCap), r.marginBand);
    float const mb = Detail::Band(std::min(b.margin, r.marginCap), r.marginBand);
    if (ma != mb)
        return ma > mb ? -1 : 1;

    return 0;
}

inline Outcome Judge(Candidate const& c, KiteWorld const& w, Rules const& r)
{
    int const ticks = Detail::Ticks(w, r);
    Detail::Watch const watch = Detail::MakeWatch(w, r);
    Detail::Run run = Detail::StartRun(w, r);
    Detail::Chase(run, c.track, 0, std::min(ticks, static_cast<int>(c.track.size()) - 1), c.patch, c.turnTick, w, r,
                  watch);
    return Detail::Score(c.track, c.turnTick, c.boostTick, c.hand, c.own, run, w, r, c.teleportTick);
}

inline Candidate RingCandidate(KiteWorld const& w, Rules const& r, float headingDeg, float radius, float turn,
                               int boostTick = -1)
{
    Candidate c;
    c.shape = Shape::Ring;
    c.headingDeg = headingDeg;
    c.radius = radius;
    c.turn = turn;
    c.boostTick = boostTick;
    Pace const pace = Detail::CandidatePace(w, boostTick);
    float const a = headingDeg * DEG_TO_RAD;
    AnubarakPursuit::KiterPath const path = AnubarakPursuit::MakeKiterPath(
        w.kiter, {std::cos(a), std::sin(a)}, pace, r.centre, AnubarakPursuit::PathMember{radius, turn, 1e9f});
    c.track.push_back(w.kiter);
    float s = 0.0f;
    Detail::Walk(c.track, Detail::Ticks(w, r), pace, w, r, [&path, &s](Point, float length, float)
                 {
                     s += length;
                     return Detail::AtLength(path, s);
                 });
    return c;
}

inline Candidate ArcCandidate(KiteWorld const& w, Rules const& r, float headingDeg, float turnDeg,
                              int boostTick = -1)
{
    Candidate c;
    c.shape = Shape::Arc;
    c.headingDeg = headingDeg;
    c.turn = turnDeg;
    c.boostTick = boostTick;
    float const a = headingDeg * DEG_TO_RAD;
    c.track.push_back(w.kiter);
    Detail::Walk(c.track, Detail::Ticks(w, r), Detail::CandidatePace(w, boostTick), w, r,
                 Detail::ArcStep{{std::cos(a), std::sin(a)}, turnDeg, r.arcStraightS, &r});
    return c;
}

inline Candidate MotionCandidate(KiteWorld const& w, Rules const& r, Point velocity)
{
    Candidate c;
    c.shape = Shape::Motion;
    float const speed = std::hypot(velocity.x, velocity.y);
    c.track.push_back(w.kiter);
    Point const dir = speed > 0.01f ? Point{velocity.x / speed, velocity.y / speed} : Point{1.0f, 0.0f};
    Detail::Walk(c.track, Detail::Ticks(w, r), Pace(speed), w, r, Detail::ArcStep{dir, 0.0f, 0.0f, &r});
    return c;
}

inline int NearestTick(std::vector<Point> const& track, Point at, int from, int span)
{
    int const last = static_cast<int>(track.size()) - 1;
    int best = std::clamp(from, 0, last);
    for (int i = std::max(from - span, 0); i <= std::min(last, from + span); ++i)
        if (Dist(track[static_cast<size_t>(i)], at) < Dist(track[static_cast<size_t>(best)], at))
            best = i;

    return best;
}

inline int AheadTick(std::vector<Point> const& track, int from, int maxTicks, float yards)
{
    int const last = std::min(static_cast<int>(track.size()) - 1, from + maxTicks);
    float walked = 0.0f;
    int i = std::clamp(from, 0, std::max(last, 0));
    while (i < last && walked < yards)
    {
        walked += Dist(track[static_cast<size_t>(i)], track[static_cast<size_t>(i) + 1]);
        ++i;
    }

    return i;
}

inline Candidate HeldCandidate(Candidate const& held, float elapsedS, KiteWorld const& w, Rules const& r,
                               int slackTicks = 15)
{
    Candidate c;
    c.shape = Shape::Held;
    c.headingDeg = held.headingDeg;
    c.radius = held.radius;
    c.turn = held.turn;
    c.ending = held.ending;
    c.patch = held.patch;
    c.move = held.move;
    c.hand = held.hand;
    c.own = held.own;
    c.track.push_back(w.kiter);
    if (held.track.size() < 2)
        return c;

    int const ticks = Detail::Ticks(w, r);
    int const at = NearestTick(held.track, w.kiter, static_cast<int>(std::lround(elapsedS / TICK_S)), slackTicks);
    for (size_t i = static_cast<size_t>(at) + 1; i < held.track.size() && static_cast<int>(c.track.size()) <= ticks;
         ++i)
        c.track.push_back(held.track[i]);

    c.turnTick = held.turnTick >= 0 ? std::max(held.turnTick - at, 0) : -1;
    c.boostTick = held.boostTick >= 0 && w.readyBoostS > 0.0f ? std::max(held.boostTick - at, 0) : -1;
    c.teleportTick = held.teleportTick >= at && w.teleport ? held.teleportTick - at : -1;
    if (c.patch >= 0 && c.turnTick >= 0)
    {
        Point const last = c.track.back();
        while (static_cast<int>(c.track.size()) <= ticks)
            c.track.push_back(last);

        return c;
    }

    Point dir = {1.0f, 0.0f};
    size_t const n = c.track.size();
    if (n >= 2 && Dist(c.track[n - 2], c.track[n - 1]) > 0.01f)
    {
        float const d = Dist(c.track[n - 2], c.track[n - 1]);
        dir = {(c.track[n - 1].x - c.track[n - 2].x) / d, (c.track[n - 1].y - c.track[n - 2].y) / d};
    }

    Detail::Walk(c.track, ticks, Detail::CandidatePace(w, c.boostTick), w, r, Detail::ArcStep{dir, 0.0f, 0.0f, &r});
    return c;
}

namespace Detail
{
struct Base
{
    Candidate candidate;
    Run run;
    Outcome none;
};

struct Entry
{
    int base = -1;
    int ending = -1;
    bool hand = false;
    bool own = false;
    Outcome outcome;
};

inline AnubarakPursuit::PatchRules LegRules(Rules const& r)
{
    AnubarakPursuit::PatchRules legs;
    legs.edgeRadius = r.edgeRadius;
    legs.edgeRunOn = r.edgeRunOn;
    return legs;
}

inline bool CanBoost(KiteWorld const& w) { return w.readyBoostS > 0.0f && w.readyBoostSpeed > w.pace.speed; }

inline int BoostTick(Base const& base, KiteWorld const& w, Rules const& r)
{
    int const last = std::min({ToTick(base.none.endS), static_cast<int>(base.run.spikes.size()) - 1,
                               static_cast<int>(base.candidate.track.size()) - 1});
    for (int k = 0; k <= last; ++k)
    {
        Spike const& spike = base.run.spikes[static_cast<size_t>(k)];
        if (spike.speed > w.pace.speed + 0.01f &&
            Dist(spike.pos, base.candidate.track[static_cast<size_t>(k)]) <= r.boostRange)
            return k;
    }

    return -1;
}

inline Candidate Boosted(Candidate const& c, KiteWorld const& w, Rules const& r, int boostTick)
{
    if (c.shape == Shape::Ring)
        return RingCandidate(w, r, c.headingDeg, c.radius, c.turn, boostTick);

    return ArcCandidate(w, r, c.headingDeg, c.turn, boostTick);
}

inline std::vector<Base> TeleportBases(Base const& base, KiteWorld const& w, Rules const& r, Watch const& watch)
{
    std::vector<Base> out;
    std::vector<Point> const& track = base.candidate.track;
    int const catchTick = base.none.catchS >= 0.0f ? ToTick(base.none.catchS) : -1;
    if (!w.teleport || base.candidate.teleportTick >= 0 || catchTick < 0 ||
        catchTick >= static_cast<int>(std::min(track.size(), base.run.spikes.size())))
        return out;

    int const jump = std::max(catchTick - ToTick(r.ownLeadS), 0);
    Point const at = track[static_cast<size_t>(jump)];
    Point const spike = base.run.spikes[static_cast<size_t>(jump)].pos;
    if (!OutrunsKiter(base.run.spikes[static_cast<size_t>(catchTick)], track[static_cast<size_t>(catchTick)],
                      catchTick, base.candidate.boostTick, w, r) ||
        Dist(at, w.circle) > r.teleportRange || Dist(w.circle, spike) < Dist(at, spike) + r.teleportGain)
        return out;

    float const jumpS = static_cast<float>(jump) * TICK_S;
    KiteWorld from = w;
    from.kiter = w.circle;
    from.lifeS = w.lifeS - jumpS;
    from.pace = CandidatePace(w, base.candidate.boostTick).After(jumpS);
    Point const away = Toward(spike, w.circle);
    float const awayDeg = std::atan2(away.y, away.x) / DEG_TO_RAD;
    int const ticks = Ticks(w, r);

    std::vector<Base> runs;
    auto const add = [&](Candidate const& member)
    {
        Base jumped;
        Candidate& c = jumped.candidate;
        c.shape = base.candidate.shape;
        c.headingDeg = base.candidate.headingDeg;
        c.radius = base.candidate.radius;
        c.turn = base.candidate.turn;
        c.boostTick = base.candidate.boostTick;
        c.teleportTick = jump;
        c.track.assign(track.begin(), track.begin() + jump + 1);
        c.track.insert(c.track.end(), member.track.begin(), member.track.end());
        c.track.resize(std::min(c.track.size(), static_cast<size_t>(ticks) + 1));
        while (static_cast<int>(c.track.size()) <= ticks)
            c.track.push_back(c.track.back());

        Run& run = jumped.run;
        run.spikes.assign(base.run.spikes.begin(), base.run.spikes.begin() + jump + 1);
        run.margin.assign(base.run.margin.begin(), base.run.margin.begin() + jump + 1);
        run.raidTick = base.run.raidTick >= 0 && base.run.raidTick <= jump ? base.run.raidTick : -1;
        run.tankNearTick =
            base.run.tankNearTick >= 0 && base.run.tankNearTick <= jump ? base.run.tankNearTick : -1;
        run.leftTick = base.run.leftTick;
        for (int& left : run.leftTick)
            if (left > jump)
                left = -1;

        Chase(run, c.track, jump, ticks, -1, -1, w, r, watch);
        jumped.none = Score(c.track, -1, c.boostTick, false, false, run, w, r, jump);
        runs.push_back(std::move(jumped));
    };

    for (float offset : r.teleportHeadings)
    {
        float const deg = awayDeg + offset;
        for (float radius : {r.ring, r.rim})
            for (float turn : {1.0f, -1.0f})
                add(RingCandidate(from, r, deg, radius, turn));

        for (float turn : r.teleportArcTurns)
            add(ArcCandidate(from, r, deg, turn));
    }

    std::stable_sort(runs.begin(), runs.end(),
                     [&r](Base const& a, Base const& b) { return Compare(a.none, b.none, r) < 0; });
    for (size_t i = 0; i < runs.size() && i < static_cast<size_t>(r.teleportShapes); ++i)
        out.push_back(std::move(runs[i]));

    return out;
}

inline bool RunEnding(Base const& base, int turn, int p, PatchMove move, bool hand, KiteWorld const& w,
                      Rules const& r, Watch const& watch, Candidate& c, Outcome& out)
{
    int const ticks = Ticks(w, r);
    int const baseCatch = base.none.catchS >= 0.0f ? ToTick(base.none.catchS) : -1;
    std::vector<Point> legs;
    if (turn < 0 || turn >= ticks || turn <= base.candidate.teleportTick ||
        (base.run.failTick >= 0 && turn >= base.run.failTick) ||
        (!hand && baseCatch >= 0 && baseCatch <= turn) ||
        !AnubarakPursuit::PatchMoveLegs(move, base.candidate.track[static_cast<size_t>(turn)],
                                        w.patches[static_cast<size_t>(p)].pos, LegRules(r), legs))
        return false;

    out = Outcome();
    CatchWindow window = MakeCatchWindow(w, r);
    RunEnd end;
    if (hand)
    {
        int const land = baseCatch >= 0 ? std::max(baseCatch - ToTick(r.handLeadS), 0) : -1;
        HandOffer const* offer = land >= 0 ? HandFor(w, r, base.candidate.track, land) : nullptr;
        if (!offer || turn < land ||
            !OutrunsKiter(base.run.spikes[static_cast<size_t>(baseCatch)],
                          base.candidate.track[static_cast<size_t>(baseCatch)], baseCatch, base.candidate.boostTick,
                          w, r))
            return false;

        end.handUsed = true;
        end.handSpare = offer->spare;
        out.handS = static_cast<float>(land) * TICK_S;
        out.handId = offer->id;
        out.catchS = base.none.catchS;
        out.catchPoint = base.none.catchPoint;
        PlanHand(window, land, r);
    }

    c = Candidate();
    c.shape = base.candidate.shape;
    c.headingDeg = base.candidate.headingDeg;
    c.radius = base.candidate.radius;
    c.turn = base.candidate.turn;
    c.ending = hand ? Ending::PatchHand : Ending::Patch;
    c.patch = p;
    c.move = move;
    c.turnTick = turn;
    c.boostTick = base.candidate.boostTick;
    c.teleportTick = base.candidate.teleportTick;
    c.hand = hand;
    c.track.assign(base.candidate.track.begin(), base.candidate.track.begin() + turn + 1);
    Pace const pace = CandidatePace(w, c.boostTick);

    Run run;
    run.spikes.push_back(base.run.spikes[static_cast<size_t>(turn)]);
    run.margin.push_back(base.run.margin[static_cast<size_t>(turn)]);
    run.raidTick = base.run.raidTick >= 0 && base.run.raidTick <= turn ? base.run.raidTick : -1;
    run.tankNearTick = base.run.tankNearTick >= 0 && base.run.tankNearTick <= turn ? base.run.tankNearTick : -1;
    run.leftTick = base.run.leftTick;
    for (int& left : run.leftTick)
        if (left > turn)
            left = -1;

    LegStep step{&legs, 0};
    Point at = c.track.back();
    int catchTick = -1;
    float catchMargin = 0.0f;
    int const postCatch = ToTick(r.postCatchS);
    for (int i = turn; i < ticks && (catchTick < 0 || i < catchTick + postCatch); ++i)
    {
        float const t = static_cast<float>(i) * TICK_S;
        at = OnFloor(step(at, pace.SpeedAt(t) * TICK_S * SlowAt(at, w, r), t), r);
        c.track.push_back(at);
        if (!ChaseOne(run, c.track, i, p, turn, w, r, watch))
            break;

        if (catchTick < 0 && window.Counts(i + 1) && Caught(run.spikes.back().pos, at, r))
        {
            catchTick = i + 1;
            catchMargin = run.margin.back();
        }
    }

    end.endTick = catchTick >= 0 ? catchTick : static_cast<int>(c.track.size()) - 1;
    end.margin = catchTick >= 0 ? catchMargin : run.margin.back();
    if (catchTick >= 0)
    {
        end.caught = true;
        if (out.catchS < 0.0f)
        {
            out.catchS = static_cast<float>(catchTick) * TICK_S;
            out.catchPoint = c.track[static_cast<size_t>(catchTick)];
        }
    }

    if (run.failTick >= 0 &&
        (catchTick < 0 || FailCountsAfterCatch(run, catchTick, run.spikes[static_cast<size_t>(catchTick - turn)], r)))
    {
        end.failTick = run.failTick;
        end.failPatch = run.failPatch;
        end.planned = run.failPlanned;
    }

    end.endPoint = c.track[static_cast<size_t>(end.endTick)];
    end.tankNearTick = run.tankNearTick;
    end.raidTick = run.raidTick;
    end.boostTick = c.boostTick;
    end.teleportTick = c.teleportTick;
    size_t const spikeTick = static_cast<size_t>((end.failTick >= 0 ? end.failTick : end.endTick) - turn);
    end.spike = run.spikes[spikeTick];

    out.turnS = static_cast<float>(turn) * TICK_S;
    Finish(out, end, w, r);
    return true;
}

inline void FullTrack(Candidate& c, KiteWorld const& w, Rules const& r)
{
    int const ticks = Ticks(w, r);
    if (c.patch < 0 || c.turnTick < 0 || static_cast<int>(c.track.size()) > ticks)
        return;

    std::vector<Point> legs;
    c.track.resize(static_cast<size_t>(c.turnTick) + 1);
    if (AnubarakPursuit::PatchMoveLegs(c.move, c.track.back(), w.patches[static_cast<size_t>(c.patch)].pos,
                                       LegRules(r), legs))
        Walk(c.track, ticks, CandidatePace(w, c.boostTick), w, r, LegStep{&legs, 0});

    while (static_cast<int>(c.track.size()) <= ticks)
        c.track.push_back(c.track.back());
}

inline void PatchEndings(Base const& base, int baseIndex, KiteWorld const& w, Rules const& r, Watch const& watch,
                         std::vector<Candidate>& endings, std::vector<Entry>& entries)
{
    int const ticks = Ticks(w, r);
    int const failTick = base.run.failTick >= 0 ? base.run.failTick : ticks;
    int const catchTick = base.none.catchS >= 0.0f ? ToTick(base.none.catchS) : ticks;
    int const endTick = std::min(catchTick, failTick) - 1;
    int const step = std::max(1, ToTick(r.turnStepS));
    int const allMoves = endTick - ToTick(r.edgeWindowS);
    int const first = std::max(0, endTick - ToTick(r.patchWindowS));
    bool const underHand = w.handLeftS > 0.0f;

    Candidate c;
    Outcome out;
    auto const add = [&]()
    {
        Entry entry;
        entry.base = baseIndex;
        entry.ending = static_cast<int>(endings.size());
        entry.outcome = out;
        entries.push_back(entry);
        endings.push_back(std::move(c));
    };

    for (size_t p = 0; p < w.patches.size(); ++p)
    {
        if (!w.patches[p].usable)
            continue;

        int const patch = static_cast<int>(p);
        for (int turn = endTick; turn >= first; turn -= turn > allMoves ? step : 2 * step)
            for (PatchMove move : {PatchMove::In, PatchMove::EdgeLeft, PatchMove::EdgeRight})
                if ((move == PatchMove::In || (!underHand && turn > allMoves)) &&
                    RunEnding(base, turn, patch, move, false, w, r, watch, c, out))
                    add();

        if (!underHand && !w.hands.empty() && catchTick < ticks)
        {
            int const land = std::max(catchTick - ToTick(r.handLeadS), 0);
            for (int turn = land; turn < land + ToTick(r.handS - r.handMarginS); turn += step)
                if (RunEnding(base, turn, patch, PatchMove::In, true, w, r, watch, c, out))
                    add();
        }
    }
}
}

inline Plan PlanKite(KiteWorld const& w, Candidate const* held, float heldAgeS, float heldElapsedS,
                     Rules const& r = Rules())
{
    Plan plan;
    int const ticks = Detail::Ticks(w, r);
    Detail::Watch const watch = Detail::MakeWatch(w, r);

    std::vector<Detail::Base> bases;
    size_t const shapes = static_cast<size_t>(r.headings) * (4 + r.arcTurns.size());
    bases.reserve(Detail::CanBoost(w) ? shapes * 2 : shapes);
    auto const addBase = [&](Candidate&& c)
    {
        Detail::Base base;
        base.candidate = std::move(c);
        base.run = Detail::StartRun(w, r);
        Detail::Chase(base.run, base.candidate.track, 0, ticks, -1, -1, w, r, watch);
        base.none =
            Detail::Score(base.candidate.track, -1, base.candidate.boostTick, false, false, base.run, w, r);
        bases.push_back(std::move(base));
    };

    std::vector<float> radii = {r.ring, r.rim};
    if (w.teleport)
        radii.push_back(r.teleportRing);

    for (int h = 0; h < r.headings; ++h)
    {
        float const deg = 360.0f * static_cast<float>(h) / static_cast<float>(r.headings);
        for (float radius : radii)
            for (float turn : {1.0f, -1.0f})
                addBase(RingCandidate(w, r, deg, radius, turn));

        for (float turn : r.arcTurns)
            addBase(ArcCandidate(w, r, deg, turn));
    }

    std::vector<size_t> order(bases.size());
    for (size_t i = 0; i < order.size(); ++i)
        order[i] = i;

    std::stable_sort(order.begin(), order.end(),
                     [&](size_t a, size_t b) { return Compare(bases[a].none, bases[b].none, r) < 0; });
    std::vector<uint8_t> ended(bases.size(), 0);
    size_t const top = std::min(order.size(), static_cast<size_t>(r.endingShapes));
    for (size_t i = 0; i < top; ++i)
        ended[order[i]] = 1;

    for (Patch const& patch : w.patches)
    {
        if (!patch.usable)
            continue;

        std::vector<std::pair<int, size_t>> nearby;
        for (size_t i = 0; i < bases.size(); ++i)
        {
            int const last = static_cast<int>(bases[i].none.endS / TICK_S);
            for (int k = std::min(last, static_cast<int>(bases[i].candidate.track.size()) - 1); k > 0; --k)
                if (Dist(bases[i].candidate.track[static_cast<size_t>(k)], patch.pos) <= r.patchNear)
                {
                    nearby.emplace_back(k, i);
                    break;
                }
        }

        std::sort(nearby.begin(), nearby.end(), [](auto const& a, auto const& b) { return a.first > b.first; });
        for (size_t n = 0; n < nearby.size() && n < static_cast<size_t>(r.nearShapes); ++n)
            ended[nearby[n].second] = 1;
    }

    if (Detail::CanBoost(w))
        for (size_t i = 0, plain = bases.size(); i < plain; ++i)
        {
            int const boostTick = ended[i] ? Detail::BoostTick(bases[i], w, r) : -1;
            if (boostTick < 0)
                continue;

            addBase(Detail::Boosted(bases[i].candidate, w, r, boostTick));
            ended.push_back(1);
        }

    if (w.teleport)
        for (size_t i = 0, plain = bases.size(); i < plain; ++i)
        {
            Candidate const& c = bases[i].candidate;
            if (!ended[i] && !(c.shape == Shape::Ring && c.radius == r.teleportRing))
                continue;

            std::vector<Detail::Base> jumps = Detail::TeleportBases(bases[i], w, r, watch);
            for (Detail::Base& jump : jumps)
            {
                bases.push_back(std::move(jump));
                ended.push_back(1);
            }
        }

    std::vector<Detail::Entry> entries;
    std::vector<Candidate> endings;
    entries.reserve(bases.size() * 4);
    for (size_t i = 0; i < bases.size(); ++i)
    {
        Detail::Base const& base = bases[i];
        auto const add = [&](bool hand, bool own, Outcome const& outcome)
        {
            Detail::Entry entry;
            entry.base = static_cast<int>(i);
            entry.hand = hand;
            entry.own = own;
            entry.outcome = outcome;
            entries.push_back(entry);
        };

        add(false, false, base.none);
        if (base.none.catchS < 0.0f)
            continue;

        std::vector<Point> const& track = base.candidate.track;
        int const boostTick = base.candidate.boostTick;
        int const teleportTick = base.candidate.teleportTick;
        if (w.own)
            add(false, true, Detail::Score(track, -1, boostTick, false, true, base.run, w, r, teleportTick));

        if (!w.hands.empty() && w.handLeftS <= 0.0f)
        {
            add(true, false, Detail::Score(track, -1, boostTick, true, false, base.run, w, r, teleportTick));
            if (w.own)
                add(true, true, Detail::Score(track, -1, boostTick, true, true, base.run, w, r, teleportTick));
        }
    }

    for (size_t i = 0; i < bases.size(); ++i)
        if (ended[i])
            Detail::PatchEndings(bases[i], static_cast<int>(i), w, r, watch, endings, entries);

    plan.judged = static_cast<int>(entries.size());
    if (entries.empty())
        return plan;

    size_t best = 0;
    for (size_t i = 1; i < entries.size(); ++i)
        if (Compare(entries[i].outcome, entries[best].outcome, r) < 0)
            best = i;

    Detail::Entry const& pick = entries[best];
    if (pick.ending >= 0)
    {
        plan.candidate = std::move(endings[static_cast<size_t>(pick.ending)]);
        if (pick.outcome.boostS < 0.0f)
            plan.candidate.boostTick = -1;

        Detail::FullTrack(plan.candidate, w, r);
    }
    else
    {
        plan.candidate = std::move(bases[static_cast<size_t>(pick.base)].candidate);
        plan.candidate.hand = pick.hand;
        plan.candidate.own = pick.own;
        plan.candidate.ending = pick.hand ? Ending::Hand : pick.own ? Ending::Own : Ending::None;
        if (pick.outcome.boostS < 0.0f)
            plan.candidate.boostTick = -1;
    }

    plan.valid = true;
    plan.outcome = pick.outcome;
    if (!held || held->track.size() < 2)
        return plan;

    Candidate keep = HeldCandidate(*held, heldElapsedS, w, r);
    Outcome const keepOut = Judge(keep, w, r);
    ++plan.judged;
    int const head = Compare(plan.outcome, keepOut, r, 6);
    bool const beaten = head < 0 || (head == 0 && plan.outcome.endS > keepOut.endS + r.keepEndS);
    float const turn = Detail::TurnDegrees(Detail::Heading(keep.track), Detail::Heading(plan.candidate.track));
    bool const waits = turn > r.turnWaitDegrees && heldAgeS < r.turnWaitS;
    if (!beaten || waits)
    {
        plan.candidate = std::move(keep);
        plan.outcome = keepOut;
        plan.kept = true;
    }

    return plan;
}

inline Plan PlanMotion(KiteWorld const& w, Point velocity, Rules const& r = Rules())
{
    Plan plan;
    Candidate c = MotionCandidate(w, r, velocity);
    if (!w.hands.empty() && w.handLeftS <= 0.0f)
    {
        c.ending = Ending::Hand;
        c.hand = true;
    }

    plan.outcome = Judge(c, w, r);
    plan.candidate = std::move(c);
    plan.valid = true;
    plan.judged = 1;
    return plan;
}
}

#endif
