/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakSpheres.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

#include "AnubarakCommon.h"
#include "AnubarakDodge.h"
#include "AnubarakKite.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "Timer.h"
#include "ToCData.h"

using namespace EncounterHelpers;
using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr float ANUBARAK_STOCK_SPIKE_CLEARANCE = ANUBARAK_SUBMERGE_PATCH_CLEARANCE_MIN;
constexpr uint32 ANUBARAK_KITE_SPHERES_PER_SUBMERGE = 2;
constexpr float ANUBARAK_KITE_PRESHOT_LEFT_S = 30.0f;
constexpr float ANUBARAK_KITE_SPHERE_FLOOR = 50.0f;
constexpr float ANUBARAK_KITE_SPHERE_TANK_CLEARANCE = ANUBARAK_SUBMERGE_PATCH_CLEARANCE_MIN + 14.0f;
constexpr float ANUBARAK_SPHERE_STAND_SLACK = 1.0f;

bool FallingNear(std::vector<Creature*> const& spheres, Position const& point)
{
    for (Creature* sphere : spheres)
        if (IsFrostSphereFalling(sphere) &&
            sphere->GetExactDist2d(point.GetPositionX(), point.GetPositionY()) <= ANUBARAK_TANK_PATCH_LATCH)
            return true;

    return false;
}

bool InAnubarakPit(Player* player)
{
    return player->GetPositionZ() < ANUBARAK_PIT_CEILING_Z &&
           Dist2d(player->GetPosition(), ANUBARAK_ROOM_CENTER) <= ANUBARAK_PIT_RADIUS;
}

bool SpikeBehind(Player* kiter, Creature* spike, Position const& stand)
{
    return spike->GetExactDist2d(stand.GetPositionX(), stand.GetPositionY()) >
           kiter->GetExactDist2d(stand.GetPositionX(), stand.GetPositionY());
}

Creature* KiteSphere(std::vector<Creature*> const& flying, Player* target, Creature* spike)
{
    Creature* best = nullptr;
    bool bestAhead = false;
    float bestDist = 0.0f;
    for (Creature* sphere : flying)
    {
        Vec2 away = Delta(spike->GetPosition(), sphere->GetPosition());
        float const length = Length(away);
        bool ahead = false;
        if (length > 0.5f)
        {
            away = {away.x / length, away.y / length};
            ahead = SpikeBehind(target, spike, Offset(sphere->GetPosition(), away, ANUBARAK_KITE_STAND_OFFSET));
        }

        float const dist = target->GetExactDist2d(sphere->GetPositionX(), sphere->GetPositionY());
        if (!best || (ahead && !bestAhead) || (ahead == bestAhead && dist < bestDist))
        {
            best = sphere;
            bestAhead = ahead;
            bestDist = dist;
        }
    }

    return best;
}

bool TankPairSphere(AnubarakState const& state, Creature* sphere)
{
    auto const home = state.sphereHomes.find(sphere->GetGUID());
    return home != state.sphereHomes.end() &&
           (home->second == ANUBARAK_TANK_HOME_NORTH || home->second == ANUBARAK_TANK_HOME_SOUTH);
}

std::vector<Creature*> SideCandidates(AnubarakState const& state, std::vector<Creature*> const& flying, bool heroic)
{
    if (!heroic || state.firstPairDone)
        return flying;

    std::vector<Creature*> pair;
    for (Creature* sphere : flying)
        if (TankPairSphere(state, sphere))
            pair.push_back(sphere);

    return pair.empty() ? flying : pair;
}

bool UsableKitePatch(Creature* sphere, AnubarakState const& state, std::vector<Position> const& tankSpots, bool heroic)
{
    ObjectGuid const guid = sphere->GetGUID();
    return IsPermafrostPatch(sphere) && guid != state.patch0 && guid != state.patch1 &&
           !(heroic && NearTankPatch(sphere->GetPosition(), tankSpots));
}

void OpenKiteBudget(AnubarakState& state, uint32 flying, uint32 kitePatches, uint32 now)
{
    if (state.kiteBudgetSet)
        return;

    bool const due = state.phaseValue == AnubarakPhase::Submerged ||
                     (state.phaseValue == AnubarakPhase::Surface && state.firstPairDone &&
                      SurfacedLeftS(state, now) <= ANUBARAK_KITE_PRESHOT_LEFT_S);
    if (!due)
        return;

    state.kiteBudgetSet = true;
    state.kiteBudgetFlying = flying;
    state.kiteLeftover = std::min(kitePatches, ANUBARAK_KITE_SPHERES_PER_SUBMERGE);
}

uint32 KiteSpheresDowned(AnubarakState const& state, uint32 flying)
{
    uint32 const shot = state.kiteBudgetFlying > flying ? state.kiteBudgetFlying - flying : 0;
    return shot + state.kiteLeftover;
}

Creature* NearestCenterSphere(std::vector<Creature*> const& spheres)
{
    Creature* best = nullptr;
    float bestDist = 0.0f;
    for (Creature* sphere : spheres)
    {
        float const dist = Dist2d(sphere->GetPosition(), ANUBARAK_ROOM_CENTER);
        if (!best || dist < bestDist)
        {
            best = sphere;
            bestDist = dist;
        }
    }

    return best;
}

template <typename Qualifies, typename Prefers>
Creature* HeldOrPick(std::vector<Creature*> const& flying, std::vector<SphereDuty> const& previous,
                     Qualifies const& qualifies, Prefers const& prefers, Player* target, Creature* spike)
{
    Creature* held = nullptr;
    for (SphereDuty const& duty : previous)
        if (std::strcmp(duty.label, "stock") == 0)
            if (Creature* sphere = FindSphere(flying, duty.sphere); !held && sphere && qualifies(sphere))
                held = sphere;

    if (held && prefers(held))
        return held;

    std::vector<Creature*> open;
    std::vector<Creature*> preferred;
    for (Creature* sphere : flying)
    {
        if (!qualifies(sphere))
            continue;

        open.push_back(sphere);
        if (prefers(sphere))
            preferred.push_back(sphere);
    }

    if (!preferred.empty())
        open = std::move(preferred);
    else if (held)
        return held;

    if (open.empty())
        return nullptr;

    return target && spike ? KiteSphere(open, target, spike) : NearestCenterSphere(open);
}

bool ClearOfTankPatches(Position const& at, std::vector<Position> const& tanks)
{
    return std::none_of(tanks.begin(), tanks.end(), [&at](Position const& tank)
                        { return Dist2d(at, tank) < ANUBARAK_KITE_SPHERE_TANK_CLEARANCE; });
}

template <typename Taken>
Creature* PreSubmergeKiteSphere(Player* bot, AnubarakState const& state, std::vector<Creature*> const& flying,
                                std::vector<SphereDuty> const& previous, Taken const& taken)
{
    Creature* boss = GetAnubarak(bot);
    if (!state.submergeSpotValid && !boss)
        return nullptr;

    Position const spot = state.submergeSpotValid ? state.submergeSpot : boss->GetPosition();
    float const clearance = std::max(state.submergeSpotValid ? state.submergeSpotClearance : 0.0f,
                                     ANUBARAK_STOCK_SPIKE_CLEARANCE);
    std::vector<Position> const tanks = LatchedTankSpots(bot, state);
    auto const qualifies = [&](Creature* sphere)
    {
        Position const& at = sphere->GetPosition();
        return !taken(sphere) && Dist2d(at, ANUBARAK_ROOM_CENTER) <= ANUBARAK_KITE_SPHERE_FLOOR &&
               Dist2d(at, spot) >= clearance &&
               (!state.raidPointValid ||
                SegmentDistance2d(spot, state.raidPoint, at) > ANUBARAK_SPIKE_ROUTE_CLEARANCE) &&
               !NearTankPatch(at, tanks);
    };

    auto const prefers = [&tanks](Creature* sphere) { return ClearOfTankPatches(sphere->GetPosition(), tanks); };
    return HeldOrPick(flying, previous, qualifies, prefers, nullptr, nullptr);
}

template <typename Taken>
Creature* HeroicKiteSphere(Player* bot, AnubarakState const& state, std::vector<Creature*> const& flying,
                           std::vector<SphereDuty> const& previous, Creature* spike, Player* target,
                           Taken const& taken)
{
    bool const spikeUp = spike && spike->IsAlive();
    if (!spikeUp && !state.submergePosValid)
        return nullptr;

    Position const from = spikeUp ? spike->GetPosition() : state.submergePos;
    std::vector<Position> const tanks = LatchedTankSpots(bot, state);
    auto const qualifies = [&](Creature* sphere)
    {
        Position const& at = sphere->GetPosition();
        return !taken(sphere) && (state.firstPairDone || !TankPairSphere(state, sphere)) &&
               Dist2d(at, ANUBARAK_ROOM_CENTER) <= ANUBARAK_KITE_SPHERE_FLOOR &&
               Dist2d(at, from) > ANUBARAK_STOCK_SPIKE_CLEARANCE &&
               (!spikeUp || !target ||
                SegmentDistance2d(spike->GetPosition(), target->GetPosition(), at) > ANUBARAK_SPIKE_LANE_CLEARANCE) &&
               !NearTankPatch(at, tanks);
    };

    auto const prefers = [&tanks](Creature* sphere) { return ClearOfTankPatches(sphere->GetPosition(), tanks); };
    return HeldOrPick(flying, previous, qualifies, prefers, spikeUp ? target : nullptr, spikeUp ? spike : nullptr);
}

struct SphereShooter
{
    Player* player;
    bool parked;
};

template <typename Taken>
Creature* StockSphere(std::vector<Creature*> const& flying, std::vector<SphereDuty> const& previous,
                      Position const& spikeFrom, Creature* spike, Player* target, Taken const& taken)
{
    auto const qualifies = [&](Creature* sphere)
    {
        if (taken(sphere) || Dist2d(sphere->GetPosition(), spikeFrom) <= ANUBARAK_STOCK_SPIKE_CLEARANCE)
            return false;

        return !spike || !target ||
               SegmentDistance2d(spike->GetPosition(), target->GetPosition(), sphere->GetPosition()) >
                   ANUBARAK_SPIKE_LANE_CLEARANCE;
    };

    for (SphereDuty const& duty : previous)
        if (std::strcmp(duty.label, "stock") == 0)
            if (Creature* held = FindSphere(flying, duty.sphere))
                if (qualifies(held))
                    return held;

    Creature* best = nullptr;
    float bestDist = 0.0f;
    for (Creature* sphere : flying)
    {
        if (!qualifies(sphere))
            continue;

        float const dist = Dist2d(sphere->GetPosition(), ANUBARAK_ROOM_CENTER);
        if (!best || dist < bestDist)
        {
            best = sphere;
            bestDist = dist;
        }
    }

    return best;
}

char const* const SIDE_LABELS[2] = {"0", "1"};
char const* const KITE_LABEL = "kite";

bool GripperReady(Player* member, ObjectGuid const& pickup, std::vector<ObjectGuid> const& busy)
{
    return member && member->IsAlive() && GET_PLAYERBOT_AI(member) && member->getClass() == CLASS_DEATH_KNIGHT &&
           member->HasSpell(SPELL_DEATH_GRIP) && !member->HasAura(SPELL_MARK) && InAnubarakPit(member) &&
           member->GetGUID() != pickup && std::find(busy.begin(), busy.end(), member->GetGUID()) == busy.end() &&
           member->GetSpellHistory()->GetRemainingCooldown(SPELL_DEATH_GRIP) <= ANUBARAK_GRIP_COOLDOWN_WAIT_MS;
}

Player* PickGripper(Player* bot, AnubarakState const& state, uint8 side, std::vector<ObjectGuid> const& busy,
                    bool farGrip = false)
{
    ObjectGuid const pickup = PickupGuid(bot, state);
    auto const eligible = [&](Player* member) { return GripperReady(member, pickup, busy); };

    Player* own = state.sideTanks[side].IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, state.sideTanks[side]);
    if (eligible(own) && !farGrip)
        return own;

    Player* best = nullptr;
    ForEachGroupMember(bot, [&](Player* member)
    {
        if (eligible(member) && member->GetGUID() != state.sideTanks[0] && member->GetGUID() != state.sideTanks[1] &&
            (!best || member->GetGUID() < best->GetGUID()))
            best = member;

        return false;
    });

    if (best)
        return best;

    if (farGrip)
        return eligible(own) ? own : nullptr;

    uint8 const otherSide = 1 - side;
    Player* other =
        state.sideTanks[otherSide].IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, state.sideTanks[otherSide]);
    return eligible(other) && !AnyBurrower(bot, state) ? other : nullptr;
}

template <typename Taken>
Creature* GripSphere(std::vector<GripDuty> const& previous, std::vector<Creature*> const& flying, Position const& spot,
                     uint8 side, float within, Taken const& taken)
{
    auto const reach = [&](Creature* sphere)
    {
        return !taken(sphere) &&
               sphere->GetExactDist(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ()) <= within;
    };

    for (GripDuty const& duty : previous)
        if (duty.side == side)
            if (Creature* held = FindSphere(flying, duty.sphere))
                if (reach(held))
                    return held;

    Creature* best = nullptr;
    float bestDist = 0.0f;
    for (Creature* sphere : flying)
    {
        if (!reach(sphere))
            continue;

        float const dist = sphere->GetExactDist(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ());
        if (!best || dist < bestDist)
        {
            best = sphere;
            bestDist = dist;
        }
    }

    return best;
}

Position GripStand(Player* bot, Position const& spot, Position const& otherSpot, Creature* sphere)
{
    if (sphere->GetExactDist(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ()) <= ANUBARAK_GRIP_RANGE)
        return spot;

    Vec2 toward = Delta(spot, sphere->GetPosition());
    float const length = Length(toward);
    if (length < 1.0f)
        return spot;

    toward = {toward.x / length, toward.y / length};
    Vec2 away = Delta(otherSpot, spot);
    float const awayLength = Length(away);
    if (awayLength >= 1.0f)
    {
        away = {away.x / awayLength, away.y / awayLength};
        float const along = toward.x * away.x + toward.y * away.y;
        if (along < 0.0f)
        {
            toward = {toward.x - along * away.x, toward.y - along * away.y};
            float const sideways = Length(toward);
            if (sideways < 0.1f)
                return spot;

            toward = {toward.x / sideways, toward.y / sideways};
        }
    }

    float const height = sphere->GetPositionZ() - spot.GetPositionZ();
    float const flat = std::sqrt(std::max(ANUBARAK_GRIP_RANGE * ANUBARAK_GRIP_RANGE - height * height, 0.0f));
    float const step = std::clamp(length - flat + ANUBARAK_GRIP_REACH_MARGIN, 0.0f, ANUBARAK_GRIP_STEP_OUT);
    return ValidateFloorPoint(bot, Offset(spot, toward, step));
}

constexpr float ANUBARAK_FAR_GRIP_TURNS_DEG[] = {0.0f, 20.0f, -20.0f, 40.0f, -40.0f};

bool FarGripStand(Player* dk, Creature* sphere, Position const& spot, Position& out)
{
    Vec2 toward = Delta(sphere->GetPosition(), spot);
    float const length = Length(toward);
    float const height = sphere->GetPositionZ() - spot.GetPositionZ();
    float const flat = std::sqrt(std::max(ANUBARAK_GRIP_RANGE * ANUBARAK_GRIP_RANGE - height * height, 0.0f)) -
                       ANUBARAK_GRIP_REACH_MARGIN;
    if (length < 1.0f || flat < 1.0f)
        return false;

    toward = {toward.x / length, toward.y / length};
    Creature* spike = GetPursuingSpike(dk);
    Player* kiter = spike ? GetSpikeTarget(dk) : nullptr;
    Position const base(sphere->GetPositionX(), sphere->GetPositionY(), spot.GetPositionZ());
    for (float degrees : ANUBARAK_FAR_GRIP_TURNS_DEG)
    {
        Position const raw = Offset(base, Rotate(toward, degrees * ANUBARAK_DEG_TO_RAD), flat);
        if (spike && (Dist2d(raw, spike->GetPosition()) < ANUBARAK_SPIKE_DANGER_RADIUS_FAST ||
                      (kiter && SegmentDistance2d(spike->GetPosition(), kiter->GetPosition(), raw) <
                                    ANUBARAK_SPIKE_LANE_CLEARANCE_FAST)))
            continue;

        Position valid;
        if (OnFloor(dk, raw, valid) && sphere->GetExactDist(valid.GetPositionX(), valid.GetPositionY(),
                                                            valid.GetPositionZ()) <= ANUBARAK_GRIP_RANGE)
        {
            out = valid;
            return true;
        }
    }

    return false;
}

bool GrippedDown(Creature* sphere, GripCast const& cast)
{
    return sphere->GetPositionZ() - cast.from.GetPositionZ() <= ANUBARAK_GRIP_LANDED_HEIGHT;
}

constexpr float ANUBARAK_GRIP_CLEAR = ANUBARAK_TANK_PATCH_GAP + ANUBARAK_GRIP_LANDED;

Position GripStandClear(Player* bot, Position const& stand, Creature* otherPatch, Creature* sphere)
{
    float const want = ANUBARAK_GRIP_CLEAR + ANUBARAK_TANK_PATCH_ARRIVE;
    float const dist = otherPatch ? Dist2d(stand, otherPatch->GetPosition()) : want;
    if (dist >= want || dist < 1.0f)
        return stand;

    Vec2 const away = Delta(otherPatch->GetPosition(), stand);
    Position const moved = ValidateFloorPoint(bot, Offset(stand, {away.x / dist, away.y / dist}, want - dist));
    return sphere->GetExactDist(moved.GetPositionX(), moved.GetPositionY(), moved.GetPositionZ()) <= ANUBARAK_GRIP_RANGE
               ? moved
               : stand;
}

constexpr float ANUBARAK_GRIP_RELAY_FROM = ANUBARAK_SIDE_SHOOT_FAR;
constexpr float ANUBARAK_GRIP_RELAY_REACH = ANUBARAK_GRIP_RANGE - ANUBARAK_GRIP_REACH_MARGIN;
constexpr uint32 ANUBARAK_GRIP_RELAY_WAIT_MS = 3000;

constexpr uint32 ANUBARAK_GRIP_PULL_MS = 600;
constexpr float ANUBARAK_GRIP_PULL_GAIN = 3.0f;

bool GripTookNoPull(Creature* sphere, GripCast const& cast, uint32 now)
{
    return getMSTimeDiff(cast.castMs, now) >= ANUBARAK_GRIP_PULL_MS &&
           sphere->GetExactDist(cast.from.GetPositionX(), cast.from.GetPositionY(), cast.from.GetPositionZ()) >
               cast.startDist - ANUBARAK_GRIP_PULL_GAIN;
}

Player* PickRelayLink(Player* bot, AnubarakState const& state, uint8 side, std::vector<ObjectGuid> const& busy)
{
    ObjectGuid const pickup = PickupGuid(bot, state);
    Player* own = state.sideTanks[side].IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, state.sideTanks[side]);
    if (GripperReady(own, pickup, busy))
        return own;

    Player* best = nullptr;
    ForEachGroupMember(bot, [&](Player* member)
    {
        if (GripperReady(member, pickup, busy) && member->GetGUID() != state.sideTanks[0] &&
            member->GetGUID() != state.sideTanks[1] && (!best || member->GetGUID() < best->GetGUID()))
            best = member;

        return false;
    });

    return best;
}

void PlanRelay(Player* bot, AnubarakState const& state, uint8 side, Position const& from, Position const& spot,
               std::vector<ObjectGuid> const& busy, GripRelay& relay)
{
    relay.dk.Clear();
    relay.from = from;
    relay.closed = true;
    Player* dk = PickRelayLink(bot, state, side, busy);
    if (!dk)
        return;

    std::vector<Position> const patches = PatchPositions(bot, state);
    Creature* spike = GetPursuingSpike(dk);
    Player* kiter = spike ? GetSpikeTarget(dk) : nullptr;
    for (AnubarakPursuit::Point const& point :
         AnubarakPursuit::RelayPosts(ToPoint(from), ToPoint(spot), ANUBARAK_GRIP_RELAY_REACH))
    {
        Position const raw(point.x, point.y, spot.GetPositionZ());
        if (std::any_of(patches.begin(), patches.end(),
                        [&raw](Position const& patch) { return Dist2d(raw, patch) < ANUBARAK_TANK_KEEPOUT; }))
            continue;

        if (spike && (Dist2d(raw, spike->GetPosition()) < ANUBARAK_SPIKE_DANGER_RADIUS_FAST ||
                      (kiter && SegmentDistance2d(spike->GetPosition(), kiter->GetPosition(), raw) <
                                    ANUBARAK_SPIKE_LANE_CLEARANCE_FAST)))
            continue;

        Position valid;
        if (OnFloor(dk, raw, valid))
        {
            relay.dk = dk->GetGUID();
            relay.post = valid;
            relay.closed = false;
            return;
        }
    }
}

template <typename Taken>
bool ServeSideByGrip(Player* bot, AnubarakState& state, uint8 side, Position const& spot, Position const& otherSpot,
                     Creature* otherPatch, std::vector<Creature*> const& spheres, std::vector<Creature*> const& flying,
                     std::vector<GripDuty> const& previousGrips, Taken const& taken,
                     std::vector<std::pair<char const*, Creature*>>& needs, std::vector<Creature*>& reserved,
                     uint32 now)
{
    GripCast& cast = state.grips[side];
    GripRelay& relay = state.relays[side];
    std::vector<ObjectGuid> busy;
    for (GripDuty const& duty : state.gripDuties)
        busy.push_back(duty.dk);

    if (cast.valid)
    {
        Creature* sphere = FindSphere(spheres, cast.sphere);

        if (sphere && cast.relayLink && !cast.landed && GripTookNoPull(sphere, cast, now))
        {
            cast.dk = cast.prevDk;
            cast.from = cast.prevFrom;
            cast.landed = true;
            cast.relayLink = false;
            relay = GripRelay();
        }

        Player* dk = ObjectAccessor::GetPlayer(*bot, cast.dk);
        if (IsFrostSphereFlying(sphere) && dk && dk->IsAlive())
        {
            Position const other = otherPatch ? otherPatch->GetPosition() : otherSpot;
            Position const at = sphere->GetPosition();
            if (GrippedDown(sphere, cast) &&
                (Dist2d(at, cast.from) <= ANUBARAK_GRIP_LANDED ||
                 (Dist2d(at, spot) <= ANUBARAK_SIDE_SHOOT_FAR && Dist2d(at, other) >= ANUBARAK_TANK_PATCH_GAP)))
                cast.landed = true;

            bool const live = cast.landed || (getMSTimeDiff(cast.castMs, now) < ANUBARAK_GRIP_JUDGE_MS &&
                                              !GripTookNoPull(sphere, cast, now));
            if (live && !relay.closed && Dist2d(cast.from, spot) > ANUBARAK_GRIP_RELAY_FROM)
            {
                if (relay.dk.IsEmpty() || Dist2d(relay.from, cast.from) > ANUBARAK_GRIP_LANDED)
                {
                    std::vector<ObjectGuid> others = busy;
                    others.push_back(cast.dk);
                    PlanRelay(bot, state, side, cast.from, spot, others, relay);
                }

                if (cast.landed && !relay.landedMs)
                    relay.landedMs = now;

                Player* next = relay.dk.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, relay.dk);
                if (next && GripperReady(next, PickupGuid(bot, state), busy) &&
                    (!relay.landedMs || getMSTimeDiff(relay.landedMs, now) < ANUBARAK_GRIP_RELAY_WAIT_MS))
                {
                    state.gripDuties.push_back({cast.dk, sphere->GetGUID(), side, cast.from});
                    state.gripDuties.push_back({relay.dk, sphere->GetGUID(), side, relay.post, true});
                    reserved.push_back(sphere);
                    return true;
                }

                relay.dk.Clear();
                relay.closed = true;
            }

            if (live && !(cast.landed && otherPatch && Dist2d(at, other) < ANUBARAK_TANK_PATCH_GAP))
            {
                state.gripDuties.push_back({cast.dk, sphere->GetGUID(), side, cast.from});
                if (cast.landed)
                {
                    state.grippedFor[sphere->GetGUID()] = side;
                    if (Dist2d(cast.from, spot) > ANUBARAK_GRIP_STEP_OUT + ANUBARAK_TANK_PATCH_ARRIVE)
                        state.farGripped.insert(sphere->GetGUID());

                    needs.emplace_back(SIDE_LABELS[side], sphere);
                }
                else
                    reserved.push_back(sphere);

                return true;
            }

            state.grippedFor.erase(sphere->GetGUID());
            state.farGripped.erase(sphere->GetGUID());
        }

        cast = GripCast();
    }

    relay = GripRelay();
    Player* dk = PickGripper(bot, state, side, busy);
    if (!dk)
        return false;

    auto const blocked = [&](Creature* sphere)
    {
        return taken(sphere) || Dist2d(sphere->GetPosition(), otherSpot) <= ANUBARAK_SIDE_SHOOT_NEAR ||
               std::any_of(previousGrips.begin(), previousGrips.end(), [&](GripDuty const& duty)
                           { return duty.side != side && duty.sphere == sphere->GetGUID(); });
    };

    Position stand = spot;
    Creature* sphere = GripSphere(previousGrips, flying, spot, side, ANUBARAK_GRIP_RANGE, blocked);
    if (!sphere)
    {
        sphere = GripSphere(previousGrips, flying, spot, side, ANUBARAK_GRIP_RANGE + ANUBARAK_GRIP_STEP_OUT, blocked);
        if (sphere)
            stand = GripStand(bot, spot, otherSpot, sphere);
    }

    if (sphere)
        stand = GripStandClear(bot, stand, otherPatch, sphere);

    if (!sphere)
    {
        Creature* distant = GripSphere(previousGrips, flying, spot, side, ANUBARAK_ROOM_RADIUS, blocked);
        Player* farDk = distant ? PickGripper(bot, state, side, busy, true) : nullptr;
        Position farStand;
        if (farDk && FarGripStand(farDk, distant, spot, farStand))
        {
            dk = farDk;
            sphere = distant;
            stand = farStand;
        }
    }

    state.gripDuties.push_back({dk->GetGUID(), sphere ? sphere->GetGUID() : ObjectGuid::Empty, side, stand});
    if (!sphere)
        return false;

    if (Dist2d(stand, spot) > ANUBARAK_GRIP_RELAY_FROM)
    {
        busy.push_back(dk->GetGUID());
        PlanRelay(bot, state, side, stand, spot, busy, relay);
        if (Player* next = relay.dk.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, relay.dk))
            state.gripDuties.push_back({relay.dk, sphere->GetGUID(), side, relay.post, true});

        relay.closed = false;
    }

    reserved.push_back(sphere);
    return true;
}

template <typename Taken>
Creature* SideSphere(AnubarakState const& state, uint8 side, Position const& spot, Position const* other,
                     std::vector<Creature*> const& flying, std::vector<SphereDuty> const& previous, Taken const& taken,
                     uint32 now, bool nearOnly)
{
    auto const fits = [&](Creature* sphere, float within)
    {
        return !taken(sphere) && Dist2d(sphere->GetPosition(), spot) <= within &&
               (!other || Dist2d(sphere->GetPosition(), *other) >= ANUBARAK_TANK_PATCH_GAP);
    };

    float const keep = nearOnly ? ANUBARAK_SIDE_SHOOT_NEAR : ANUBARAK_SIDE_SHOOT_FAR;
    for (SphereDuty const& duty : previous)
        if (std::strcmp(duty.label, SIDE_LABELS[side]) == 0)
            if (Creature* held = FindSphere(flying, duty.sphere))
                if (fits(held, keep))
                    return held;

    float const within = !nearOnly && getMSTimeDiff(state.needs[side].sinceMs, now) >= ANUBARAK_SIDE_SHOOT_WAIT_MS
                             ? ANUBARAK_SIDE_SHOOT_FAR
                             : ANUBARAK_SIDE_SHOOT_NEAR;
    Creature* best = nullptr;
    float bestDist = 0.0f;
    for (Creature* sphere : flying)
    {
        if (!fits(sphere, within))
            continue;

        float const dist = Dist2d(sphere->GetPosition(), spot);
        if (!best || dist < bestDist)
        {
            best = sphere;
            bestDist = dist;
        }
    }

    return best;
}

void ComputeDuties(Player* bot, AnubarakState& state)
{
    std::vector<SphereDuty> const previous = std::move(state.duties);
    state.duties.clear();
    std::vector<GripDuty> const previousGrips = std::move(state.gripDuties);
    state.gripDuties.clear();

    std::vector<SphereShooter> shooters;
    ForEachGroupMember(bot, [&](Player* member)
    {
        if (!member->IsAlive() || !GET_PLAYERBOT_AI(member) || !PlayerbotAI::IsRangedDps(member) ||
            member->getClass() == CLASS_WARLOCK || member->HasAura(SPELL_MARK) || !InAnubarakPit(member))
            return false;

        Position spot;
        auto const mine = state.mine.find(member->GetGUID());
        bool const held =
            mine != state.mine.end() && mine->second.dodgeHold && GetAnubarakDodgeHold(member, spot);
        if (held && Dist2d(member->GetPosition(), spot) > ANUBARAK_DODGE_HOLD_TRIGGER)
            return false;

        shooters.push_back({member, held});
        return false;
    });

    std::sort(shooters.begin(), shooters.end(), [](SphereShooter const& a, SphereShooter const& b)
              { return a.player->GetGUID() < b.player->GetGUID(); });

    std::vector<Creature*> const spheres = ResolveSpheres(bot, state);
    std::vector<Creature*> flying;
    for (Creature* sphere : spheres)
        if (IsFrostSphereFlying(sphere))
            flying.push_back(sphere);

    std::vector<std::pair<char const*, Creature*>> needs;
    std::vector<Creature*> reserved;
    auto const taken = [&needs, &reserved](Creature* sphere)
    {
        return std::find(reserved.begin(), reserved.end(), sphere) != reserved.end() ||
               std::any_of(needs.begin(), needs.end(),
                           [sphere](std::pair<char const*, Creature*> const& need) { return need.second == sphere; });
    };

    bool const heroic = AnubarakHeroic(bot);
    ObjectGuid const tankPatches[2] = {state.patch0, state.patch1};
    uint32 const now = getMSTime();

    if (state.phaseValue == AnubarakPhase::Surface || state.phaseValue == AnubarakPhase::Swarm)
    {
        bool const tenManHeroic = heroic && !bot->GetMap()->Is25ManRaid();

        for (GripCast const& cast : state.grips)
            if (cast.valid)
                if (Creature* sphere = FindSphere(flying, cast.sphere))
                    reserved.push_back(sphere);

        Position const spots[2] = {SideSpot(state, spheres, tankPatches, 0),
                                   SideSpot(state, spheres, tankPatches, 1)};
        std::vector<Creature*> const sideFlying = SideCandidates(state, flying, heroic);
        bool open[2] = {false, false};
        for (uint8 side = 0; side < 2; ++side)
        {
            SideNeed& need = state.needs[side];
            if (LatchedTankPatch(bot, state, side) || FallingFor(state, spheres, side, spots[side], spots[1 - side]) ||
                (tenManHeroic && state.sideTanks[side].IsEmpty()))
            {
                need = SideNeed();
                continue;
            }

            if (!need.open)
            {
                need.open = true;
                need.sinceMs = now;
            }

            open[side] = true;
        }

        auto const otherOf = [&](uint8 side, Position& other)
        {
            if (Creature* patch = PatchToBe(state, spheres, tankPatches, 1 - side))
            {
                other = patch->GetPosition();
                return true;
            }

            if (std::any_of(state.gripDuties.begin(), state.gripDuties.end(),
                            [side](GripDuty const& duty) { return duty.side != side; }))
            {
                other = spots[1 - side];
                return true;
            }

            bool found = false;
            for (auto const& [label, sphere] : needs)
            {
                if (std::strcmp(label, SIDE_LABELS[1 - side]) == 0)
                {
                    other = sphere->GetPosition();
                    found = true;
                }
            }

            return found;
        };

        bool served[2] = {false, false};
        for (uint8 side = 0; side < 2; ++side)
        {
            if (!open[side] || state.grips[side].valid)
                continue;

            Position other;
            bool const hasOther = otherOf(side, other);
            if (Creature* sphere = SideSphere(state, side, spots[side], hasOther ? &other : nullptr, sideFlying,
                                              previous, taken, now, true))
            {
                needs.emplace_back(SIDE_LABELS[side], sphere);
                served[side] = true;
            }
        }

        for (uint8 side = 0; side < 2; ++side)
        {
            if (!open[side] || served[side])
                continue;

            // keep this read in the loop, side 0's grip may have just failed
            Creature* const otherPatch = PatchToBe(state, spheres, tankPatches, 1 - side);
            if (ServeSideByGrip(bot, state, side, spots[side], otherPatch ? otherPatch->GetPosition() : spots[1 - side],
                                otherPatch, spheres, sideFlying, previousGrips, taken, needs, reserved, now))
                continue;

            Position other;
            bool const hasOther = otherOf(side, other);
            if (Creature* sphere = SideSphere(state, side, spots[side], hasOther ? &other : nullptr, sideFlying,
                                              previous, taken, now, false))
                needs.emplace_back(SIDE_LABELS[side], sphere);
        }

    }
    else
    {
        state.needs[0] = SideNeed();
        state.needs[1] = SideNeed();
        state.grips[0] = GripCast();
        state.grips[1] = GripCast();
        state.relays[0] = GripRelay();
        state.relays[1] = GripRelay();
    }

    Player* target = GetSpikeTarget(bot);
    Creature* spike = ResolveCreature(bot, state.spikeGuid);
    if (!heroic && target && spike && spike->IsAlive() && !FallingNear(spheres, target->GetPosition()) &&
        !KitePatchAvailable(target, state))
    {
        std::vector<Creature*> open;
        for (Creature* sphere : flying)
            if (!taken(sphere))
                open.push_back(sphere);

        if (Creature* sphere = KiteSphere(open, target, spike))
            needs.emplace_back(KITE_LABEL, sphere);
    }

    bool const surfaced = state.phaseValue == AnubarakPhase::Surface;
    if (state.phaseValue == AnubarakPhase::Submerged || (heroic && surfaced))
    {
        std::vector<Position> const tankSpots = LatchedTankSpots(bot, state);
        uint32 ready = 0;
        uint32 kitePatches = 0;
        for (Creature* sphere : spheres)
        {
            bool const stray = UsableKitePatch(sphere, state, tankSpots, heroic);
            kitePatches += stray ? 1 : 0;
            if (IsFrostSphereFalling(sphere) || stray)
                ++ready;
        }

        if (heroic)
        {
            uint32 const left = static_cast<uint32>(flying.size());
            OpenKiteBudget(state, left, kitePatches, now);
            uint32 const downed = KiteSpheresDowned(state, left);
            uint32 const missing = ready < ANUBARAK_P2_PATCH_STOCK_HEROIC ? ANUBARAK_P2_PATCH_STOCK_HEROIC - ready : 0;
            uint32 const budget =
                downed < ANUBARAK_KITE_SPHERES_PER_SUBMERGE ? ANUBARAK_KITE_SPHERES_PER_SUBMERGE - downed : 0;
            uint32 const want = state.kiteBudgetSet ? std::min(missing, budget) : 0;
            for (uint32 i = 0; i < want; ++i)
            {
                Creature* sphere = surfaced ? PreSubmergeKiteSphere(bot, state, flying, previous, taken)
                                            : HeroicKiteSphere(bot, state, flying, previous, spike, target, taken);
                if (!sphere)
                    break;

                needs.emplace_back("stock", sphere);
            }
        }
        else
        {
            bool const spikeUp = spike && spike->IsAlive();
            Creature* boss = GetAnubarak(bot);
            if (ready < ANUBARAK_P2_PATCH_STOCK && (spikeUp || boss))
            {
                Position const from = spikeUp ? spike->GetPosition() : boss->GetPosition();
                if (Creature* sphere = StockSphere(flying, previous, from, spikeUp ? spike : nullptr, target, taken))
                    needs.emplace_back("stock", sphere);
            }
        }
    }

    if (shooters.empty())
        return;

    auto const assigned = [&state](ObjectGuid guid)
    {
        return std::any_of(state.duties.begin(), state.duties.end(),
                           [guid](SphereDuty const& duty) { return duty.shooter == guid; });
    };
    auto const eligible = [](SphereShooter const& shooter, Creature* sphere)
    { return !shooter.parked || AnubarakSphereInReach(shooter.player, sphere); };
    auto const staffed = [&state](char const* label, ObjectGuid sphere)
    {
        return std::count_if(state.duties.begin(), state.duties.end(), [label, sphere](SphereDuty const& duty)
                             { return duty.sphere == sphere && std::strcmp(duty.label, label) == 0; });
    };
    auto const wanted = [surfaced](char const* label)
    {
        return surfaced && std::strcmp(label, "stock") == 0 ? ANUBARAK_SHOOTERS_PER_STOCK_UP
                                                            : ANUBARAK_SHOOTERS_PER_NEED;
    };

    for (auto const& [label, sphere] : needs)
    {
        ObjectGuid const sphereGuid = sphere->GetGUID();
        for (SphereDuty const& duty : previous)
        {
            if (staffed(label, sphereGuid) >= wanted(label))
                break;

            if (duty.sphere != sphereGuid || std::strcmp(duty.label, label) != 0 || assigned(duty.shooter))
                continue;

            auto const shooter = std::find_if(shooters.begin(), shooters.end(), [&duty](SphereShooter const& s)
                                              { return s.player->GetGUID() == duty.shooter; });
            if (shooter != shooters.end() && eligible(*shooter, sphere))
                state.duties.push_back({duty.shooter, sphereGuid, label});
        }
    }

    for (auto const& [label, sphere] : needs)
    {
        ObjectGuid const sphereGuid = sphere->GetGUID();
        while (staffed(label, sphereGuid) < wanted(label))
        {
            SphereShooter const* nearest = nullptr;
            float nearestDist = 0.0f;
            for (SphereShooter const& shooter : shooters)
            {
                if (assigned(shooter.player->GetGUID()) || !eligible(shooter, sphere))
                    continue;

                float const dist = shooter.player->GetExactDist2d(sphere->GetPositionX(), sphere->GetPositionY());
                if (!nearest || dist < nearestDist)
                {
                    nearest = &shooter;
                    nearestDist = dist;
                }
            }

            if (!nearest)
                break;

            state.duties.push_back({nearest->player->GetGUID(), sphereGuid, label});
        }
    }
}

}

void RefreshDuties(Player* bot, AnubarakState* state)
{
    Group* group = bot->GetGroup();
    ObjectGuid const groupGuid = group ? group->GetGUID() : bot->GetGUID();
    uint32 const now = getMSTime();
    if (!state->dutyMemoValid || state->dutyMemoMs != now || state->dutyGroup != groupGuid)
    {
        state->dutyMemoValid = true;
        state->dutyMemoMs = now;
        state->dutyGroup = groupGuid;
        ComputeDuties(bot, *state);
    }
}

Creature* GetAnubarakSphereToShoot(Player* bot)
{
    if (!bot || !PlayerbotAI::IsRangedDps(bot))
        return nullptr;

    AnubarakState const* state = StateOf(GET_PLAYERBOT_AI(bot));
    if (!state)
        return nullptr;

    for (SphereDuty const& duty : state->duties)
    {
        if (duty.shooter != bot->GetGUID())
            continue;

        Creature* sphere = ResolveCreature(bot, duty.sphere);
        if (!IsFrostSphereFlying(sphere))
            break;

        return sphere;
    }

    return nullptr;
}

bool GetAnubarakGripDuty(Player* bot, AnubarakGripDuty& out)
{
    out = AnubarakGripDuty();
    if (!bot || bot->getClass() != CLASS_DEATH_KNIGHT)
        return false;

    AnubarakState const* state = StateOf(GET_PLAYERBOT_AI(bot));
    GripDuty const* duty = nullptr;
    if (state)
        for (GripDuty const& candidate : state->gripDuties)
            if (candidate.dk == bot->GetGUID())
                duty = &candidate;

    if (!duty)
        return false;

    out.side = duty->side;
    out.spot = duty->stand;
    Creature* sphere = ResolveCreature(bot, duty->sphere);
    out.sphere = IsFrostSphereFlying(sphere) ? sphere : nullptr;

    bool const ready = out.sphere && !bot->GetSpellHistory()->GetRemainingCooldown(SPELL_DEATH_GRIP);
    bool const inReach = ready && bot->GetExactDist(out.sphere) <= ANUBARAK_GRIP_RANGE;
    std::vector<Creature*> const spheres = ResolveSpheres(bot, *state);
    ObjectGuid const held[2] = {state->patch0, state->patch1};
    Position const sideSpot = SideSpot(*state, spheres, held, duty->side);
    Creature* otherPatch = PatchToBe(*state, spheres, held, 1 - duty->side);
    Position const otherSpot = otherPatch ? otherPatch->GetPosition() : SideSpot(*state, spheres, held, 1 - duty->side);
    bool const offOther =
        Dist2d(bot->GetPosition(), otherSpot) + ANUBARAK_TANK_PATCH_ARRIVE >= Dist2d(sideSpot, otherSpot) &&
        (!otherPatch || Dist2d(bot->GetPosition(), otherSpot) >= ANUBARAK_GRIP_CLEAR);
    bool const reachesFromHere =
        inReach && offOther &&
        Dist2d(bot->GetPosition(), sideSpot) <= ANUBARAK_GRIP_STEP_OUT + ANUBARAK_TANK_PATCH_ARRIVE;
    bool const reachesEarly = inReach && Dist2d(bot->GetPosition(), sideSpot) <=
                                             Dist2d(out.spot, sideSpot) + ANUBARAK_TANK_PATCH_ARRIVE;

    GripCast const& cast = state->grips[duty->side];
    GripRelay const& relay = state->relays[duty->side];
    if (duty->relay)
    {
        if (relay.landedMs && reachesEarly)
            out.step = AnubarakGripStep::Cast;
        else if (Dist2d(bot->GetPosition(), out.spot) > ANUBARAK_TANK_PATCH_ARRIVE)
            out.step = AnubarakGripStep::Walk;
        else
            out.step = AnubarakGripStep::Hold;
    }
    else if (cast.valid && cast.dk == bot->GetGUID())
        out.step = cast.landed && relay.dk.IsEmpty() ? AnubarakGripStep::Kill : AnubarakGripStep::Hold;
    else if (reachesFromHere || (reachesEarly && offOther))
        out.step = AnubarakGripStep::Cast;
    else if (Dist2d(bot->GetPosition(), out.spot) > ANUBARAK_TANK_PATCH_ARRIVE)
        out.step = AnubarakGripStep::Walk;
    else if (ready)
        out.step = AnubarakGripStep::Cast;
    else
        out.step = AnubarakGripStep::Hold;

    return true;
}

Creature* GetAnubarakDutySphere(Player* bot)
{
    if (Creature* sphere = GetAnubarakSphereToShoot(bot))
        return sphere;

    AnubarakGripDuty grip;
    return GetAnubarakGripDuty(bot, grip) &&
                   (grip.step == AnubarakGripStep::Kill || grip.step == AnubarakGripStep::Cast)
               ? grip.sphere
               : nullptr;
}

bool AnubarakSphereInReach(Player* bot, Unit* sphere)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    if (!botAI || !sphere)
        return false;

    float const reach = botAI->GetRange("spell") - ANUBARAK_SHOOT_MARGIN;
    return bot->IsWithinDist3d(sphere->GetPositionX(), sphere->GetPositionY(), sphere->GetPositionZ(), reach) &&
           bot->IsWithinLOSInMap(sphere);
}

bool GetAnubarakSphereStand(Player* bot, Unit* sphere, Position& out)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    if (!botAI || !sphere)
        return false;

    float const reach = botAI->GetRange("spell") - ANUBARAK_SHOOT_MARGIN - ANUBARAK_SPHERE_STAND_SLACK;
    float const height = sphere->GetPositionZ() - bot->GetPositionZ();
    if (reach <= std::fabs(height))
        return false;

    float const across = std::sqrt(reach * reach - height * height);
    Position const ground(sphere->GetPositionX(), sphere->GetPositionY(), bot->GetPositionZ());
    Vec2 dir = Delta(ground, bot->GetPosition());
    float const length = Length(dir);
    if (length < ANUBARAK_SPHERE_STAND_SLACK)
        return false;

    dir = {dir.x / length, dir.y / length};
    float const offset = length > across ? across : length / 2.0f;

    Position stand;
    if (!OnFloor(bot, Offset(ground, dir, offset), stand))
        return false;

    Creature* spike = GetPursuingSpike(bot);
    if (spike && Dist2d(spike->GetPosition(), stand) < ANUBARAK_SPIKE_DANGER_RADIUS)
        return false;

    if (AnubarakSpikeLaneCrosses(bot, stand))
        return false;

    for (Creature* patch : GetFrostSpheres(bot))
        if (IsPermafrostPatch(patch) && Dist2d(patch->GetPosition(), stand) < ANUBARAK_PERMAFROST_SLOW_REACH)
            return false;

    out = stand;
    return true;
}
}
