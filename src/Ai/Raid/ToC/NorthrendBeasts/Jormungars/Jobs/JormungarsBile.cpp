/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsBile.h"

#include <algorithm>
#include <functional>
#include <iterator>

#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace ToCNorthrendBeasts
{
namespace
{
constexpr uint32 BILE_SCATTER_FRESH_MS = 2000;
constexpr uint32 BILE_SCATTER_HOLD_MS = 6000;
constexpr float BILE_HEALER_REACH_PAD = 3.0f;

bool ScatterCarrier(JormungarsState const& state, WormMember const& member)
{
    return member.bot && member.bile && !member.holder && member.role != WormRole::Tank &&
           !state.carrierOf.count(member.guid);
}

std::vector<Position> UpStationaryWorms(JormungarsState const& state)
{
    std::vector<Position> worms;
    for (WormRead const& worm : state.worms)
        if (IsUp(worm) && !worm.mobile)
            worms.push_back(worm.pos);

    return worms;
}

bool ScatterSpotSafe(JormungarsState const& state, Position const& spot, float halfArc)
{
    if (ARENA_CENTER.GetExactDist2d(spot) > WORM_SPOT_FLOOR_RADIUS)
        return false;

    for (WormPool const& pool : state.pools)
        if (pool.pos.GetExactDist2d(spot) < pool.radius + WORM_POOL_TRIGGER_PAD)
            return false;

    for (WormRead const& worm : state.worms)
    {
        if (!IsUp(worm))
            continue;

        if (worm.mobile ? worm.spewArmed && InSpewDanger(worm.pos, spot.GetPositionX(), spot.GetPositionY(), halfArc)
                        : worm.pos.GetExactDist2d(spot) < WORM_SWEEP_TRIGGER)
            return false;
    }

    return true;
}
}

std::vector<HazardCircle> HealerReach(PlayerbotAI* botAI, Player* bot, JormungarsState const& state, uint32 now,
                                      float slack)
{
    std::vector<HazardCircle> reach;
    float const range =
        botAI->GetRange("heal") + bot->GetCombatReach() + DEFAULT_COMBAT_REACH - BILE_HEALER_REACH_PAD + slack;
    for (WormMember const& member : state.roster)
        if (member.bot && member.role == WormRole::Heal && member.guid != bot->GetGUID() && !member.stuck)
            reach.emplace_back(HeldSpotOf(state, member, now), range);

    return reach;
}

bool InHealerReach(std::vector<HazardCircle> const& reach, float x, float y)
{
    return reach.empty() || std::any_of(reach.begin(), reach.end(), [x, y](HazardCircle const& circle)
                                        { return circle.first.GetExactDist2d(x, y) <= circle.second; });
}

void DealBileScatter(PlayerbotAI* botAI, Map* map, JormungarsState& state, uint32 now)
{
    float const halfArc = WormSpewHalfArc(botAI);
    for (auto dealt = state.bileScatter.begin(); dealt != state.bileScatter.end();)
    {
        WormMember const* member = FindMember(state, dealt->first);
        bool const keep = member && ScatterCarrier(state, *member) &&
                          getMSTimeDiff(dealt->second.dealtMs, now) < BILE_SCATTER_HOLD_MS &&
                          ScatterSpotSafe(state, dealt->second.spot, halfArc);
        dealt = keep ? std::next(dealt) : state.bileScatter.erase(dealt);
    }

    for (auto tried = state.bileScatterTried.begin(); tried != state.bileScatterTried.end();)
        tried = getMSTimeDiff(tried->second, now) < BILE_SCATTER_FRESH_MS ? std::next(tried)
                                                                          : state.bileScatterTried.erase(tried);

    std::vector<WormMember const*> fresh;
    for (WormMember const& member : state.roster)
        if (ScatterCarrier(state, member) && member.bileAgeMs < BILE_SCATTER_FRESH_MS &&
            !state.bileScatter.count(member.guid) && !state.bileScatterTried.count(member.guid))
            fresh.push_back(&member);

    if (fresh.empty())
        return;

    std::sort(fresh.begin(), fresh.end(),
              [](WormMember const* lhs, WormMember const* rhs) { return lhs->guid < rhs->guid; });

    std::vector<Position> const sweeps = UpStationaryWorms(state);
    std::vector<ObjectGuid> pending;
    for (WormMember const* member : fresh)
        pending.push_back(member->guid);

    for (WormMember const* member : fresh)
    {
        pending.erase(std::remove(pending.begin(), pending.end(), member->guid), pending.end());
        std::vector<HazardCircle> circles;
        for (WormMember const& other : state.roster)
            if (other.bile && other.guid != member->guid &&
                std::find(pending.begin(), pending.end(), other.guid) == pending.end())
                circles.emplace_back(HeldSpotOf(state, other, now), WORM_BILE_CLEARANCE);

        bool const shares = std::any_of(state.roster.begin(), state.roster.end(), [&](WormMember const& other)
                                        {
                                            return other.bile && other.guid != member->guid &&
                                                   other.pos.GetExactDist2d(member->pos) < WORM_BILE_CLEARANCE;
                                        });
        Player* player = shares ? ObjectAccessor::GetPlayer(map, member->guid) : nullptr;
        PlayerbotAI* memberAI = player ? GET_PLAYERBOT_AI(player) : nullptr;
        if (!memberAI)
            continue;

        for (WormPool const& pool : state.pools)
            circles.emplace_back(pool.pos, pool.radiusSoon + WORM_POOL_CLEARANCE_PAD);
        for (Position const& worm : sweeps)
            circles.emplace_back(worm, WORM_SWEEP_CLEARANCE);

        std::vector<HazardCircle> withClean = circles;
        for (WormMember const& other : state.roster)
            if (other.guid != member->guid && !other.toxin && !other.bile)
                withClean.emplace_back(HeldSpotOf(state, other, now), WORM_BILE_CLEARANCE);

        WormAccept accept;
        accept.path = PathFrom(player, state);
        accept.path.sweeps = sweeps;
        for (WormRead const& worm : state.worms)
            if (IsUp(worm) && worm.mobile && worm.spewArmed)
                accept.cones.push_back(worm.pos);
        accept.coneArc = halfArc + WORM_SPEW_CLEAR_PAD;
        accept.path.cones = accept.cones;
        accept.path.coneArc = accept.coneArc;
        auto const safe = [&accept](float x, float y) { return AcceptFailure(accept, x, y, true, false) == nullptr; };

        bool const clearHere =
            std::none_of(withClean.begin(), withClean.end(), [member](HazardCircle const& circle)
                         { return circle.first.GetExactDist2d(member->pos) < circle.second; });
        if (clearHere && safe(member->pos.GetPositionX(), member->pos.GetPositionY()))
        {
            state.bileScatter[member->guid] = {member->pos, now};
            continue;
        }

        std::function<bool(float, float)> inReach;
        std::vector<HazardCircle> const healers = member->role == WormRole::Heal
                                                      ? std::vector<HazardCircle>()
                                                      : HealerReach(memberAI, player, state, now, 0.0f);
        Unit* target = memberAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        if (member->role == WormRole::Ranged && target && target->IsAlive())
        {
            Position const at = target->GetPosition();
            float const range =
                memberAI->GetRange("spell") + player->GetCombatReach() + target->GetCombatReach() - 1.0f;
            inReach = [at, range, healers](float x, float y)
            { return at.GetExactDist2d(x, y) <= range && InHealerReach(healers, x, y); };
        }
        else if (!healers.empty())
            inReach = [healers](float x, float y) { return InHealerReach(healers, x, y); };

        HazardSweepCache sweep;
        Position const prefer = Jittered(member->pos, member->guid);
        if (circles.empty())
            circles.emplace_back(member->pos, 0.0f);

        auto const search =
            [&](std::vector<HazardCircle> const& hazards, std::function<bool(float, float)> const& accepts)
        {
            return FindNearestPositionClearOfHazards(player, hazards, WORM_SEARCH_RADIUS, 2.0f,
                                                     static_cast<float>(M_PI) / 8.0f, &prefer, accepts, &sweep);
        };
        auto const reachable = [&](float x, float y) { return safe(x, y) && (!inReach || inReach(x, y)); };

        Position spot = search(withClean, reachable);
        if (spot == Position() && inReach)
            spot = search(withClean, safe);
        if (spot == Position())
            spot = search(circles, reachable);
        if (spot == Position() && inReach)
            spot = search(circles, safe);

        if (spot != Position())
            state.bileScatter[member->guid] = {spot, now};
        else
            state.bileScatterTried[member->guid] = now;
    }
}
}
