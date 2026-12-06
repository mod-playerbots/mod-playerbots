/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsCure.h"

#include <algorithm>
#include <cfloat>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Player.h"

namespace ToCNorthrendBeasts
{
namespace
{
constexpr float SWEEP_CURE_GAP = WORM_SWEEP_PATH_RADIUS - WORM_CURE_REACH + 1.0f;

float RunTrigger(WormMember const& carrier) { return RunsFar(carrier) ? WORM_RUN_TRIGGER : WORM_CURE_TRIGGER; }
}

bool RunsFar(WormMember const& carrier) { return carrier.toxin && carrier.snare <= WORM_TOXIN_STUCK_SLOW; }

bool CureReachable(JormungarsState const& state, WormMember const& walker, WormMember const& partner)
{
    if (walker.stationaryHolder)
        return true;

    for (WormRead const& worm : state.worms)
        if (IsUp(worm) && !worm.mobile && worm.pos.GetExactDist2d(partner.pos) < SWEEP_CURE_GAP)
            return false;

    return true;
}

void PairRunners(JormungarsState& state)
{
    std::unordered_map<ObjectGuid, ObjectGuid> const previous = std::move(state.runnerOf);
    state.runnerOf.clear();
    state.carrierOf.clear();

    std::vector<WormMember const*> stuck;
    std::vector<WormMember const*> runners;
    for (WormMember const& member : state.roster)
    {
        if (member.stuck)
            stuck.push_back(&member);
        if (member.runner)
            runners.push_back(&member);
    }

    if (stuck.empty() || runners.empty())
        return;

    std::sort(stuck.begin(), stuck.end(),
              [](WormMember const* lhs, WormMember const* rhs) { return lhs->guid < rhs->guid; });

    auto const assign = [&state](WormMember const* carrier, ObjectGuid const& runner)
    {
        state.runnerOf[carrier->guid] = runner;
        state.carrierOf[runner] = carrier->guid;
    };

    auto const nearestFree = [&state, &runners](WormMember const* carrier, float maxDist) -> WormMember const*
    {
        WormMember const* best = nullptr;
        float bestDist = 0.0f;
        for (WormMember const* runner : runners)
        {
            if (state.carrierOf.count(runner->guid) || !CureReachable(state, *runner, *carrier))
                continue;

            float const dist = carrier->pos.GetExactDist(runner->pos);
            if (dist > maxDist)
                continue;

            if (!best || dist < bestDist || (!(bestDist < dist) && runner->guid < best->guid))
            {
                best = runner;
                bestDist = dist;
            }
        }

        return best;
    };

    for (WormMember const* carrier : stuck)
        if (WormMember const* runner = nearestFree(carrier, RunTrigger(*carrier)))
            assign(carrier, runner->guid);

    for (WormMember const* carrier : stuck)
    {
        if (state.runnerOf.count(carrier->guid))
            continue;

        auto const kept = previous.find(carrier->guid);
        if (kept == previous.end() || state.carrierOf.count(kept->second))
            continue;

        bool const stillRunner = std::any_of(runners.begin(), runners.end(), [&](WormMember const* runner)
                                             { return runner->guid == kept->second &&
                                                      CureReachable(state, *runner, *carrier); });
        if (stillRunner)
            assign(carrier, kept->second);
    }

    for (WormMember const* carrier : stuck)
    {
        if (state.runnerOf.count(carrier->guid))
            continue;

        if (WormMember const* runner = nearestFree(carrier, FLT_MAX))
            assign(carrier, runner->guid);
    }
}

CurePairing PairingOf(JormungarsState const& state, Player* bot, WormMember const* me, BeastsTankDuty duty)
{
    CurePairing pairing;
    if (!me)
        return pairing;

    auto const assigned = state.carrierOf.find(me->guid);
    if (assigned != state.carrierOf.end())
        pairing.carrier = FindMember(state, assigned->second);

    bool const walks = !me->stuck || (duty == BeastsTankDuty::None && !state.runnerOf.count(me->guid));
    if (!me->toxin || me->bile || !walks)
        return pairing;

    float nearestDist = 0.0f;
    for (WormMember const& member : state.roster)
    {
        if (!member.bile || member.guid == me->guid || !CureReachable(state, *me, member))
            continue;

        float const dist = bot->GetExactDist(member.pos);
        if (!pairing.nearestBile || dist < nearestDist)
        {
            pairing.nearestBile = &member;
            nearestDist = dist;
        }
    }

    auto const hold = state.holds.find(me->guid);
    if (!pairing.nearestBile || hold == state.holds.end() || hold->second.view.reason != WormMoveReason::Cure)
        return pairing;

    WormMember const* kept = FindMember(state, hold->second.partner);
    if (kept && kept->bile && CureReachable(state, *me, *kept) &&
        (nearestDist > WORM_CURE_TRIGGER || bot->GetExactDist(kept->pos) <= WORM_CURE_TRIGGER))
        pairing.nearestBile = kept;

    return pairing;
}
}
