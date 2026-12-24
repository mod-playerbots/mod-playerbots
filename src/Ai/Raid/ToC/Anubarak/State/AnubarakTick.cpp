/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakState.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "AnubarakBurrowers.h"
#include "AnubarakCommon.h"
#include "AnubarakHands.h"
#include "AnubarakHealing.h"
#include "AnubarakKite.h"
#include "AnubarakSends.h"
#include "AnubarakSpheres.h"
#include "AnubarakStands.h"
#include "AnubarakStateWrite.h"
#include "AnubarakTanks.h"
#include "AnubarakThreat.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCData.h"
#include "ToCSharedHelpers.h"

using namespace EncounterHelpers;
using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr uint32 ANUBARAK_PULL_GAP_MS = 5000;

constexpr float ANUBARAK_GATHER_STEP = 12.0f;
constexpr float ANUBARAK_GATHER_STEP_REACH = 45.0f;

constexpr uint32 ANUBARAK_PUSH_WINDOW_MS = 30000;
constexpr uint32 ANUBARAK_PUSH_MIN_SPAN_MS = 15000;
constexpr uint32 ANUBARAK_PUSH_SAMPLE_MS = 1000;

constexpr float ANUBARAK_PUSH_DISCOUNT = 0.75f;
constexpr float ANUBARAK_PUSH_SHARE_FLOOR = 0.25f;

constexpr float ANUBARAK_SWARM_IGNORE_S = 10.0f;

constexpr uint32 ANUBARAK_SWARM_TTD_MIN_MS = 2000;
constexpr uint32 ANUBARAK_SWARM_HEALTH_SAMPLE_MS = 1000;
constexpr uint32 ANUBARAK_SWARM_WAVE_READ_MS = 2000;

constexpr uint32 ANUBARAK_HUMAN_SIDE_DWELL_MS = 3000;

constexpr float ANUBARAK_STILL_DRIFT = 0.3f;

constexpr uint8 ANUBARAK_SPHERE_HOME_COUNT = 6;
const Position ANUBARAK_NORTH_EXITS[] = {{694.50f, 185.36f, 142.12f}, {740.18f, 193.44f, 142.12f}};
const Position ANUBARAK_SOUTH_EXITS[] = {{694.89f, 102.48f, 142.12f}, {731.99f, 83.38f, 142.12f}};

constexpr float ANUBARAK_RAID_POINT_OFFSET = 18.0f;
constexpr float ANUBARAK_RAID_POINT_SLACK = 0.5f;

std::vector<uint32> const SWEEP_ENTRIES = {
    static_cast<uint32>(ToCNpcs::NPC_FROST_SPHERE),
    static_cast<uint32>(ToCNpcs::NPC_PURSUING_SPIKE),
    static_cast<uint32>(ToCNpcs::NPC_NERUBIAN_BURROWER),
    static_cast<uint32>(ToCNpcs::NPC_SWARM_SCARAB),
};

void ClearPullLatches(AnubarakState& state)
{
    state.swarm = false;
    state.swarmBurrowers.clear();
    state.swarmHealth.clear();
    state.pushSamples.clear();
    state.push = false;
    state.waveLeave = false;
    state.waveReadMs = 0;
    state.waveAlive = 0;
    state.phaseValue = AnubarakPhase::None;
    state.phaseMemoValid = false;
    state.dutyMemoValid = false;
    state.strikeMemoValid = false;
    state.submergeSpotValid = false;
    state.submergeDragStarted = false;
    state.mainTank.Clear();
    state.sideTanks[0].Clear();
    state.sideTanks[1].Clear();
    state.standIn = -1;
    state.humanSwapValid = false;
    state.deadSideTanks.clear();
    state.patch0 = ObjectGuid::Empty;
    state.patch1 = ObjectGuid::Empty;
    state.focus0 = ObjectGuid::Empty;
    state.focus1 = ObjectGuid::Empty;
    state.wave = 0;
    state.dpsSide.clear();
    state.dpsSideValid = false;
    state.sideMelee.clear();
    state.sideMeleeOn[0] = false;
    state.sideMeleeOn[1] = false;
    state.sideMeleeMemoValid = false;
    state.exits.clear();
    state.lateLeft.clear();
    state.waveSeen = false;
    state.mine.clear();
    state.settles.clear();
    state.sending = 0;
    state.sendTrackMs = 0;
    state.sent.clear();
    state.sendMet.clear();
    state.sendUnder.clear();
    state.sendBelow.clear();
    state.sendStands.clear();
    state.sendFrost.clear();
    state.sendCalls[0] = SendCall();
    state.sendCalls[1] = SendCall();
    state.waveCount[0] = 0;
    state.waveCount[1] = 0;
    state.sendSides[0] = SendSide();
    state.sendSides[1] = SendSide();
    state.send0 = ObjectGuid::Empty;
    state.send1 = ObjectGuid::Empty;
    state.sendOrder.clear();
    state.sendShooters.clear();
    state.sendHoldValid[0] = false;
    state.sendHoldValid[1] = false;
    state.sendMeetValid[0] = false;
    state.sendMeetValid[1] = false;
    state.sendHoldTried = false;
    state.kiteBudgetSet = false;
    state.kiteBudgetFlying = 0;
    state.kiteLeftover = 0;
    state.kitePatchesSeen.clear();
    state.kitePatchesSpent = 0;
    state.tankPatchSeen[0] = false;
    state.tankPatchSeen[1] = false;
    state.kitePatchKiter.Clear();
    state.kiteStage = KiteStageRead();
    state.kitePlan = KitePlan();
    state.escortPost = EscortPostLatch();
    state.escortPatch = EscortPatchLatch();
    state.standby.Clear();
    state.standbyKiter.Clear();
    state.submerges = 0;
    state.submergePosValid = false;
    state.needs[0] = SideNeed();
    state.needs[1] = SideNeed();
    for (GripCast& cast : state.grips)
        cast = GripCast();
    state.gripDuties.clear();
    state.grippedFor.clear();
    state.farGripped.clear();
    state.sphereHomes.clear();
    state.firstPairDone = false;
    state.refillKeyValid = false;
    state.refillValid[0] = false;
    state.refillValid[1] = false;
    state.raidPointValid = false;
    state.raidPointHeld = false;
    state.duties.clear();
    state.bossStillValid = false;
    state.behindSet = false;
    state.behindStands.clear();
    state.healDuty.clear();
    state.coldOf.clear();
    state.coldAtRisk.clear();
    state.healDutySet = false;
    state.coldMemoValid = false;
    state.protect = ProtectClaim();
    state.escort = EscortRead();
    state.freedom = FreedomRead();
    state.lightJudge.Clear();
    state.lightDue = false;
    state.lightMemoValid = false;
}

void TrackBossStillness(AnubarakState& state, Creature* boss, uint32 now)
{
    bool const drifted =
        state.bossStillValid && Dist2d(boss->GetPosition(), state.bossStillPos) > ANUBARAK_STILL_DRIFT;
    if (boss->isMoving() || drifted)
    {
        state.bossStillValid = false;
        for (auto& [guid, mine] : state.mine)
            if (mine.drag.valid)
                mine.drag.bossMoved = true;

        return;
    }

    if (!state.bossStillValid)
    {
        state.bossStillValid = true;
        state.bossStillMs = now;
        state.bossStillPos = boss->GetPosition();
    }
}

void RefreshSideTanks(Player* bot, AnubarakState& state, bool placed[2])
{
    Group* group = bot->GetGroup();
    if (!group)
    {
        state.mainTank.Clear();
        state.sideTanks[0].Clear();
        state.sideTanks[1].Clear();
        return;
    }

    state.mainTank = AnubarakMainTank(bot, group, state.mainTank);
    std::vector<ObjectGuid> const roster = RankSideTanks(bot, group, state.mainTank);

    for (ObjectGuid& held : state.sideTanks)
    {
        if (held.IsEmpty() || std::find(roster.begin(), roster.end(), held) != roster.end())
            continue;

        Player* gone = ObjectAccessor::GetPlayer(*bot, held);
        if (gone && !gone->IsAlive() &&
            std::find(state.deadSideTanks.begin(), state.deadSideTanks.end(), held) == state.deadSideTanks.end())
            state.deadSideTanks.push_back(held);

        held.Clear();
    }

    state.deadSideTanks.erase(std::remove_if(state.deadSideTanks.begin(), state.deadSideTanks.end(),
                                             [bot](ObjectGuid const& guid)
                                             {
                                                 Player* tank = ObjectAccessor::GetPlayer(*bot, guid);
                                                 return !tank || tank->IsAlive();
                                             }),
                              state.deadSideTanks.end());

    for (uint8 side = 0; side < 2; ++side)
    {
        if (!state.sideTanks[side].IsEmpty())
            continue;

        for (ObjectGuid const& guid : roster)
        {
            if (guid != state.sideTanks[1 - side])
            {
                state.sideTanks[side] = guid;
                placed[side] = true;
                break;
            }
        }
    }
}

void TrackKiter(AnubarakState& state, Player* target)
{
    ObjectGuid const guid = target ? target->GetGUID() : ObjectGuid::Empty;
    if (guid == state.kiter)
        return;

    state.kiter = guid;
    state.kitePatchKiter.Clear();
    state.kitePlan = KitePlan();
    state.escortPost = EscortPostLatch();
    state.escortPatch = EscortPatchLatch();

    PlayerbotAI* kiterAI = target ? GET_PLAYERBOT_AI(target) : nullptr;
    if (kiterAI &&
        (target->GetCurrentSpell(CURRENT_GENERIC_SPELL) || target->GetCurrentSpell(CURRENT_CHANNELED_SPELL)))
        kiterAI->RequestSpellInterrupt();
}

bool SwarmStarted(Player* bot, Creature* boss)
{
    if (boss->GetHealthPct() < ANUBARAK_SWARM_HEALTH_PCT)
        return true;

    uint32 const swarm = sSpellMgr->GetSpellIdForDifficulty(SPELL_LEECHING_SWARM, boss);
    if (boss->FindCurrentSpellBySpellId(swarm))
        return true;

    bool carried = false;
    ForEachGroupMember(bot, [&](Player* member)
    {
        carried = member->HasAura(swarm);
        return carried;
    });

    return carried;
}

void RecordSphereHomes(AnubarakState& state, std::vector<Creature*> const& spheres)
{
    for (Creature* sphere : spheres)
    {
        if (!IsFrostSphereFlying(sphere) || state.sphereHomes.count(sphere->GetGUID()))
            continue;

        uint8 nearest = 0;
        for (uint8 slot = 1; slot < ANUBARAK_SPHERE_HOME_COUNT; ++slot)
            if (Dist2d(sphere->GetPosition(), ANUBARAK_SPHERE_HOMES[slot]) <
                Dist2d(sphere->GetPosition(), ANUBARAK_SPHERE_HOMES[nearest]))
                nearest = slot;

        state.sphereHomes[sphere->GetGUID()] = nearest;
    }
}

bool RefillOnFloor(Player* bot, Position raw, Position& out)
{
    Vec2 const fromCenter = Delta(ANUBARAK_ROOM_CENTER, raw);
    float const radius = Length(fromCenter);
    if (radius > ANUBARAK_REFILL_FLOOR)
        raw = Offset(ANUBARAK_ROOM_CENTER, {fromCenter.x / radius, fromCenter.y / radius}, ANUBARAK_REFILL_FLOOR);

    raw.m_positionZ = ANUBARAK_ROOM_CENTER.GetPositionZ();
    return OnFloor(bot, raw, out);
}

bool PairOnFloor(Player* bot, Position const& north, Position const& south, Position (&spots)[2])
{
    std::array<AnubarakPursuit::Point, 2> const pair = PairSpotsOf(north, south);
    float const z = ANUBARAK_ROOM_CENTER.GetPositionZ();
    return RefillOnFloor(bot, Position(pair[0].x, pair[0].y, z), spots[0]) &&
           RefillOnFloor(bot, Position(pair[1].x, pair[1].y, z), spots[1]) &&
           Dist2d(spots[0], spots[1]) >= ANUBARAK_TANK_PATCH_GAP;
}

void UpdateRefillSpots(Player* bot, AnubarakState& state, std::vector<Creature*> const& spheres)
{
    RefillKey key;
    key.firstPairDone = state.firstPairDone;
    key.held[0] = state.patch0;
    key.held[1] = state.patch1;
    for (ObjectGuid& guid : key.held)
        if (!IsPermafrostPatch(FindSphere(spheres, guid)))
            guid.Clear();

    std::vector<uint8> homes;
    for (Creature* sphere : spheres)
    {
        auto const home = state.sphereHomes.find(sphere->GetGUID());
        if (home == state.sphereHomes.end() || !(IsFrostSphereFlying(sphere) || IsFrostSphereFalling(sphere)) ||
            (key.homes & (1u << home->second)))
            continue;

        key.homes = static_cast<uint8>(key.homes | (1u << home->second));
        homes.push_back(home->second);
    }

    if (state.refillKeyValid && state.refillKey == key)
        return;

    state.refillKeyValid = true;
    state.refillKey = key;
    state.refillValid[0] = false;
    state.refillValid[1] = false;
    if (!AnubarakHeroic(bot))
        return;

    if (!key.firstPairDone)
    {
        Position spots[2];
        if (PairOnFloor(bot, ANUBARAK_SPHERE_HOMES[ANUBARAK_TANK_HOME_NORTH],
                        ANUBARAK_SPHERE_HOMES[ANUBARAK_TANK_HOME_SOUTH], spots))
            for (uint8 side = 0; side < 2; ++side)
            {
                state.refill[side] = spots[side];
                state.refillValid[side] = true;
            }

        return;
    }

    bool const open[2] = {key.held[0].IsEmpty(), key.held[1].IsEmpty()};
    if (open[0] && open[1])
    {
        int8 north = -1;
        int8 south = -1;
        float apart = 0.0f;
        for (uint8 a : homes)
            for (uint8 b : homes)
            {
                Position const& n = ANUBARAK_SPHERE_HOMES[a];
                Position const& s = ANUBARAK_SPHERE_HOMES[b];
                float const dist = Dist2d(n, s);
                if (n.GetPositionY() <= s.GetPositionY() || dist < ANUBARAK_TANK_PATCH_GAP ||
                    (north >= 0 && dist >= apart))
                    continue;

                north = static_cast<int8>(a);
                south = static_cast<int8>(b);
                apart = dist;
            }

        if (north < 0)
            return;

        Position spots[2];
        if (PairOnFloor(bot, ANUBARAK_SPHERE_HOMES[north], ANUBARAK_SPHERE_HOMES[south], spots))
            for (uint8 side = 0; side < 2; ++side)
            {
                state.refill[side] = spots[side];
                state.refillValid[side] = true;
            }

        return;
    }

    if (open[0] == open[1])
        return;

    uint8 const side = open[0] ? 0 : 1;
    Position const kept = FindSphere(spheres, key.held[1 - side])->GetPosition();
    int8 best = -1;
    float bestDist = 0.0f;
    for (uint8 slot : homes)
    {
        Position const& home = ANUBARAK_SPHERE_HOMES[slot];
        bool const past = side == 0 ? home.GetPositionY() > kept.GetPositionY()
                                    : home.GetPositionY() < kept.GetPositionY();
        float const dist = Dist2d(home, kept);
        if (!past || dist < ANUBARAK_TANK_PATCH_GAP || (best >= 0 && dist >= bestDist))
            continue;

        best = static_cast<int8>(slot);
        bestDist = dist;
    }

    if (best < 0)
        return;

    Vec2 const toward = Delta(kept, ANUBARAK_SPHERE_HOMES[best]);
    Position const raw = Offset(kept, {toward.x / bestDist, toward.y / bestDist},
                                std::min(bestDist, ANUBARAK_REFILL_MAX));
    Position spot;
    if (RefillOnFloor(bot, raw, spot) && Dist2d(spot, kept) >= ANUBARAK_TANK_PATCH_GAP)
    {
        state.refill[side] = spot;
        state.refillValid[side] = true;
    }
}

void UpdateRaidPoint(Player* bot, AnubarakState& state, Position const& spot0, Position const& spot1)
{
    bool const down = state.phaseValue == AnubarakPhase::Submerged;
    if (down && state.raidPointValid && state.raidPointHeld && state.raidPointHeldMs == state.submergedMs)
        return;

    bool const released = !down && state.raidPointHeld;
    state.raidPointHeld = down;
    state.raidPointHeldMs = state.submergedMs;
    Position const anchor((spot0.GetPositionX() + spot1.GetPositionX()) / 2.0f,
                          (spot0.GetPositionY() + spot1.GetPositionY()) / 2.0f,
                          (spot0.GetPositionZ() + spot1.GetPositionZ()) / 2.0f);
    if (!released && state.raidPointValid && Dist2d(anchor, state.raidPointAnchor) < ANUBARAK_RAID_POINT_SLACK)
        return;

    Vec2 const along = Delta(spot0, spot1);
    float const length = Length(along);
    Vec2 normal = length > 1.0f ? Vec2{-along.y / length, along.x / length} : Vec2{-1.0f, 0.0f};
    Vec2 const toCenter = Delta(anchor, ANUBARAK_ROOM_CENTER);
    float const lean = normal.x * toCenter.x + normal.y * toCenter.y;
    if (lean <= -1.0f || (lean < 1.0f && normal.x > 0.0f))
        normal = {-normal.x, -normal.y};

    state.raidPointValid = true;
    state.raidPointAnchor = anchor;
    state.raidPoint = ValidateFloorPoint(bot, Offset(anchor, normal, ANUBARAK_RAID_POINT_OFFSET));
}

void StepGatherOff(Player* bot, AnubarakState& state, Position const& patch)
{
    if (!state.raidPointValid || !state.raidPointHeld)
        return;

    Vec2 away = Delta(patch, state.raidPoint);
    float length = Length(away);
    if (length < 0.5f)
    {
        away = Delta(patch, ANUBARAK_ROOM_CENTER);
        length = Length(away);
    }

    if (length < 0.5f)
        return;

    Position const raw = Offset(state.raidPoint, {away.x / length, away.y / length}, ANUBARAK_GATHER_STEP);
    Position valid;
    if (Dist2d(raw, ANUBARAK_ROOM_CENTER) <= ANUBARAK_GATHER_STEP_REACH && OnFloor(bot, raw, valid))
        state.raidPoint = valid;
}

void FollowHumanSideTank(Player* bot, AnubarakState& state, std::vector<Creature*> const& spheres,
                         bool const placed[2], uint32 now)
{
    ObjectGuid const held[2] = {state.patch0, state.patch1};
    Position const spots[2] = {SideSpot(state, spheres, held, 0), SideSpot(state, spheres, held, 1)};
    if (HumanOnOtherSpot(bot, state.sideTanks, spots) < 0)
    {
        state.humanSwapValid = false;
        return;
    }

    if (!placed[0] && !placed[1])
    {
        if (!state.humanSwapValid)
        {
            state.humanSwapValid = true;
            state.humanSwapMs = now;
        }

        if (getMSTimeDiff(state.humanSwapMs, now) < ANUBARAK_HUMAN_SIDE_DWELL_MS)
            return;
    }

    std::swap(state.sideTanks[0], state.sideTanks[1]);
    state.humanSwapValid = false;
}

void RefreshTankPatches(AnubarakState& state, std::vector<Creature*> const& spheres)
{
    ObjectGuid held[2] = {state.patch0, state.patch1};
    for (ObjectGuid& guid : held)
        if (!IsPermafrostPatch(FindSphere(spheres, guid)))
            guid.Clear();

    for (uint8 side = 0; side < 2; ++side)
    {
        if (!held[side].IsEmpty())
            continue;

        Position const point = SideSpot(state, spheres, held, side);
        Position const otherPoint = SideSpot(state, spheres, held, 1 - side);
        Creature* other = FindSphere(spheres, held[1 - side]);
        Creature* nearest = nullptr;
        float nearestDist = 0.0f;
        bool nearestGripped = false;
        for (Creature* sphere : spheres)
        {
            if (!IsPermafrostPatch(sphere) || sphere == other || !PatchFor(state, sphere, side, point, otherPoint))
                continue;

            bool const gripped = GrippedSide(state, sphere->GetGUID()) == static_cast<int8>(side);
            if (gripped && other && Dist2d(sphere->GetPosition(), other->GetPosition()) < ANUBARAK_TANK_PATCH_GAP)
                continue;

            float const dist = Dist2d(sphere->GetPosition(), point);
            if (!nearest || (gripped && !nearestGripped) || (gripped == nearestGripped && dist < nearestDist))
            {
                nearest = sphere;
                nearestDist = dist;
                nearestGripped = gripped;
            }
        }

        if (nearest)
            held[side] = nearest->GetGUID();
    }

    for (auto it = state.grippedFor.begin(); it != state.grippedFor.end();)
    {
        bool const done = !FindSphere(spheres, it->first) || it->first == held[0] || it->first == held[1];
        if (done)
            state.farGripped.erase(it->first);

        it = done ? state.grippedFor.erase(it) : std::next(it);
    }

    state.patch0 = held[0];
    state.patch1 = held[1];
}

uint8 NorthExitSide(AnubarakState const& state)
{
    Position const spots[2] = {state.spot0, state.spot1};
    auto const yards = [&spots](uint8 north)
    {
        float sum = 0.0f;
        for (Position const& exit : ANUBARAK_NORTH_EXITS)
            sum += Dist2d(exit, spots[north]);

        for (Position const& exit : ANUBARAK_SOUTH_EXITS)
            sum += Dist2d(exit, spots[1 - north]);

        return sum;
    };

    return yards(1) < yards(0) ? 1 : 0;
}

void TrackWaves(Player* bot, AnubarakState& state, uint32 now)
{
    uint8 const northSide = NorthExitSide(state);
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
    {
        ObjectGuid const guid = burrower->GetGUID();
        if (state.exits.count(guid))
            continue;

        bool const north = burrower->GetPositionY() >= ANUBARAK_ROOM_CENTER.GetPositionY();
        uint8 const side = north ? northSide : static_cast<uint8>(1 - northSide);
        bool const late = state.phaseValue == AnubarakPhase::Surface &&
                          SurfacedLeftMs(state, now) <= ANUBARAK_LATE_WAVE_LEFT_MS;
        state.exits[guid] = BurrowerExit{side, now, late};
        if (!state.waveSeen || getMSTimeDiff(state.lastWaveMs, now) > ANUBARAK_WAVE_GAP_MS)
        {
            state.waveSeen = true;
            state.lastWaveMs = now;
            state.wave = state.wave + 1;
            state.waveCount[0] = 0;
            state.waveCount[1] = 0;
        }

        ++state.waveCount[side];
    }
}

void TrackStandIn(Player* bot, AnubarakState& state)
{
    int standIn = -1;
    Player* main = UsableTank(bot, state, state.mainTank);
    if (state.phaseValue == AnubarakPhase::Submerged && AnubarakHeroic(bot) && main && IsAnubarakTankPlayer(main))
    {
        bool const usable[2] = {UsableTank(bot, state, state.sideTanks[0]) != nullptr,
                                UsableTank(bot, state, state.sideTanks[1]) != nullptr};
        if (usable[0] != usable[1])
            standIn = usable[0] ? 1 : 0;
    }

    state.standIn = standIn;
}

void TrackLateWave(Player* bot, AnubarakState& state)
{
    bool const leave = state.phaseValue == AnubarakPhase::Surface && UsableSideTank(bot, state, 0) &&
                       UsableSideTank(bot, state, 1);
    std::unordered_set<ObjectGuid> left;
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
    {
        auto const exit = state.exits.find(burrower->GetGUID());
        if (exit == state.exits.end() || !exit->second.late)
            continue;

        if (leave && static_cast<int32>(exit->second.seenMs - state.surfacedMs) >= 0)
            left.insert(burrower->GetGUID());
        else
            exit->second.late = false;
    }

    std::vector<ObjectGuid> dropped;
    for (ObjectGuid const& guid : state.lateLeft)
        if (!left.count(guid))
            dropped.push_back(guid);

    for (ObjectGuid const& guid : dropped)
        state.lateLeft.erase(guid);

    for (ObjectGuid const& guid : left)
        state.lateLeft.insert(guid);
}

float SwarmTimeToDieS(AnubarakState const& state)
{
    if (state.swarmHealth.size() < 2)
        return -1.0f;

    auto const& [firstMs, firstHealth] = state.swarmHealth.front();
    auto const& [lastMs, lastHealth] = state.swarmHealth.back();
    uint32 const span = getMSTimeDiff(firstMs, lastMs);
    if (span < ANUBARAK_SWARM_TTD_MIN_MS || lastHealth >= firstHealth)
        return -1.0f;

    float const perS = static_cast<float>(firstHealth - lastHealth) * IN_MILLISECONDS / static_cast<float>(span);
    return static_cast<float>(lastHealth) / perS;
}

void ReadSwarmWave(Player* bot, AnubarakState& state, Creature* boss, uint32 now)
{
    if (state.swarmHealth.empty() ||
        getMSTimeDiff(state.swarmHealth.back().first, now) >= ANUBARAK_SWARM_HEALTH_SAMPLE_MS)
    {
        state.swarmHealth.emplace_back(now, boss->GetHealth());
        while (state.swarmHealth.size() > 2 &&
               getMSTimeDiff(state.swarmHealth.front().first, now) > ANUBARAK_SWARM_TTD_WINDOW_MS)
            state.swarmHealth.pop_front();
    }

    size_t alive = 0;
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
        alive += state.swarmBurrowers.count(burrower->GetGUID()) ? 0 : 1;

    bool const arrived = alive > state.waveAlive;
    state.waveAlive = alive;
    if (!alive || (!arrived && getMSTimeDiff(state.waveReadMs, now) < ANUBARAK_SWARM_WAVE_READ_MS))
        return;

    state.waveReadMs = now;
    float const ttd = SwarmTimeToDieS(state);
    state.waveLeave = ttd >= 0.0f && ttd < ANUBARAK_SWARM_IGNORE_S;
}

void CountSpentKitePatches(AnubarakState& state, std::vector<Creature*> const& spheres)
{
    ObjectGuid const tanks[2] = {state.patch0, state.patch1};
    std::unordered_set<ObjectGuid>& landed = state.kitePatchesLanded;
    landed.clear();
    for (Creature* sphere : spheres)
        if (IsPermafrostPatch(sphere) && sphere->GetGUID() != tanks[0] && sphere->GetGUID() != tanks[1])
            landed.insert(sphere->GetGUID());

    if (state.phaseValue == AnubarakPhase::Submerged)
        for (ObjectGuid const& guid : state.kitePatchesSeen)
            if (!landed.count(guid) && guid != tanks[0] && guid != tanks[1])
                ++state.kitePatchesSpent;

    state.kitePatchesSeen.swap(landed);
}

void ReadPush(Player* bot, AnubarakState& state, Creature* boss, uint32 now)
{
    if (state.push ||
        (!state.pushSamples.empty() && getMSTimeDiff(state.pushSamples.back().ms, now) < ANUBARAK_PUSH_SAMPLE_MS))
        return;

    uint32 dps = 0;
    uint32 on = 0;
    ForEachGroupMember(bot, [&](Player* member)
    {
        if (member->IsAlive() && GET_PLAYERBOT_AI(member) && IsToCDpsBot(member))
        {
            ++dps;
            on += member->GetTarget() == boss->GetGUID() ? 1 : 0;
        }

        return false;
    });

    float const health = boss->GetHealthPct();
    state.pushSamples.push_back({now, health, dps ? static_cast<float>(on) / dps : 0.0f});

    PushSample const& first = state.pushSamples.front();
    uint32 const span = getMSTimeDiff(first.ms, now);
    int32 const leftMs = SurfacedLeftMs(state, now);
    float const lost = first.healthPct - health;
    if (span < ANUBARAK_PUSH_MIN_SPAN_MS || leftMs <= 0 || leftMs > static_cast<int32>(ANUBARAK_PUSH_WINDOW_MS) ||
        lost <= 0.0f)
        return;

    float shareSum = 0.0f;
    for (PushSample const& sample : state.pushSamples)
        shareSum += sample.share;

    float const share = std::max(shareSum / state.pushSamples.size(), ANUBARAK_PUSH_SHARE_FLOOR);
    float const allOnPerS = lost * IN_MILLISECONDS / span / share * ANUBARAK_PUSH_DISCOUNT;
    float const neededS = (health - ANUBARAK_PUSH_TARGET_PCT) / allOnPerS;
    float const leftS = static_cast<float>(leftMs) / IN_MILLISECONDS;
    if (neededS > leftS)
        return;

    state.push = true;
    state.pushMs = now;
    state.pushHpPct = health;
    state.pushPerS = allOnPerS;
}

AnubarakState* Sweep(Player* bot)
{
    if (!InToCInstance(bot))
        return nullptr;

    AnubarakState& state = anubarakStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();
    if (state.sweepMemoValid && state.sweepMemoMs == now)
        return &state;

    state.sweepMemoValid = true;
    state.sweepMemoMs = now;
    state.spheres.clear();
    state.burrowers.clear();
    state.scarabs.clear();
    state.spikeGuid.Clear();

    WorldObject* origin = GetAnubarak(bot);
    if (!origin)
        origin = bot;

    static ToCEntrySet const sweepSet(SWEEP_ENTRIES);
    std::vector<Creature*> creatures;
    GetCreatureListWithEntriesInGrid(origin, creatures, sweepSet, ANUBARAK_ROOM_RADIUS);
    for (Creature* creature : creatures)
    {
        if (!creature->IsAlive())
            continue;

        switch (static_cast<ToCNpcs>(creature->GetEntry()))
        {
            case ToCNpcs::NPC_FROST_SPHERE:
                state.spheres.push_back(creature->GetGUID());
                break;
            case ToCNpcs::NPC_NERUBIAN_BURROWER:
                state.burrowers.push_back(creature->GetGUID());
                break;
            case ToCNpcs::NPC_SWARM_SCARAB:
                state.scarabs.push_back(creature->GetGUID());
                break;
            case ToCNpcs::NPC_PURSUING_SPIKE:
                state.spikeGuid = creature->GetGUID();
                break;
            default:
                break;
        }
    }

    return &state;
}

AnubarakState* ReadPhase(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!InToCInstance(bot) || !AnubarakEngaged(botAI))
        return nullptr;

    Creature* boss = GetAnubarak(bot);
    AnubarakState* state = boss ? Sweep(bot) : nullptr;
    if (!state)
        return nullptr;

    uint32 const now = getMSTime();
    if (state->phaseMemoValid && state->phaseMemoMs == now)
        return state;

    if (!state->engagedSeen || getMSTimeDiff(state->lastEngagedMs, now) > ANUBARAK_PULL_GAP_MS)
    {
        state->engagedSeen = true;
        state->pullMs = now;
        ClearPullLatches(*state);
    }

    state->lastEngagedMs = now;
    state->phaseMemoValid = true;
    state->phaseMemoMs = now;

    AnubarakPhase const before = state->phaseValue;
    if (boss->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || boss->HasAura(SPELL_SUBMERGE_ANUB))
        state->phaseValue = AnubarakPhase::Submerged;
    else
    {
        if (!state->swarm && SwarmStarted(bot, boss))
        {
            state->swarm = true;
            state->swarmMs = now;
            state->swarmHpPct = boss->GetHealthPct();
            for (auto const& seen : state->exits)
                if (Creature* burrower = ResolveCreature(bot, seen.first); burrower && burrower->IsAlive())
                    state->swarmBurrowers.insert(seen.first);
        }

        state->phaseValue = state->swarm ? AnubarakPhase::Swarm : AnubarakPhase::Surface;
    }

    if (state->phaseValue == AnubarakPhase::Surface &&
        (before == AnubarakPhase::None || before == AnubarakPhase::Submerged))
    {
        state->surfacedMs = now;
        state->surfacedHpPct = boss->GetHealthPct();
        state->submergeSpotValid = false;
        state->submergeDragStarted = false;
        state->kiteBudgetSet = false;
    }

    bool const submerging = state->phaseValue == AnubarakPhase::Submerged && before == AnubarakPhase::Surface;
    if (submerging)
    {
        ++state->submerges;
        state->kitePatchesSpent = 0;
        state->submergedMs = now;
        state->submergePosValid = true;
        state->submergePos = boss->GetPosition();
        state->behindSet = false;
        state->behindStands.clear();
        for (auto& [guid, mine] : state->mine)
            mine.behindGone = false;
    }

    TrackBossStillness(*state, boss, now);
    if (state->phaseValue == AnubarakPhase::Submerged)
        for (auto& [guid, mine] : state->mine)
        {
            mine.drag = DragLegLatch();
            mine.dragFreeValid = false;
        }

    if (state->phaseValue == AnubarakPhase::Surface)
        ReadPush(bot, *state, boss, now);
    else
    {
        state->pushSamples.clear();
        state->push = false;
    }

    if (state->swarm && AnubarakHeroic(bot))
        ReadSwarmWave(bot, *state, boss, now);

    std::vector<Creature*> const spheres = ResolveSpheres(bot, *state);
    std::vector<Position> lostAt;
    for (uint8 side = 0; side < 2; ++side)
    {
        ObjectGuid const guid = side == 0 ? state->patch0 : state->patch1;
        if (guid.IsEmpty())
            continue;

        Creature* patch = FindSphere(spheres, guid);
        if (IsPermafrostPatch(patch))
        {
            state->tankPatchSeen[side] = true;
            state->tankPatchPos[side] = patch->GetPosition();
            continue;
        }

        if (state->tankPatchSeen[side])
            lostAt.push_back(state->tankPatchPos[side]);

        state->tankPatchSeen[side] = false;
    }

    RecordSphereHomes(*state, spheres);
    RefreshTankPatches(*state, spheres);
    if (AnubarakHeroic(bot))
        CountSpentKitePatches(*state, spheres);
    if (!state->patch0.IsEmpty() && !state->patch1.IsEmpty())
        state->firstPairDone = true;

    UpdateRefillSpots(bot, *state, spheres);

    bool placed[2] = {false, false};
    RefreshSideTanks(bot, *state, placed);
    FollowHumanSideTank(bot, *state, spheres, placed, now);
    TrackStandIn(bot, *state);

    ObjectGuid const held[2] = {state->patch0, state->patch1};
    Position const spots[2] = {SideSpot(*state, spheres, held, 0), SideSpot(*state, spheres, held, 1)};
    state->spot0 = spots[0];
    state->spot1 = spots[1];
    UpdateRaidPoint(bot, *state, spots[0], spots[1]);
    if (state->phaseValue == AnubarakPhase::Submerged && AnubarakHeroic(bot))
        for (Position const& patch : lostAt)
            StepGatherOff(bot, *state, patch);

    TrackWaves(bot, *state, now);
    TrackLateWave(bot, *state);
    TrackKiter(*state, GetSpikeTarget(bot));
    TrackSettles(bot, *state);
    TrackSends(bot, *state, boss, now);

    return state;
}
}

void TickAnubarak(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!InToCInstance(bot) || !AnubarakEngaged(botAI))
        return;

    Sweep(bot);
    AnubarakState* state = ReadPhase(botAI);
    if (!state)
        return;

    UpdateThreatCap(bot, state);
    RefreshProtection(bot, state);
    if (bot->HasAura(SPELL_MARK) && AnubarakHeroic(bot))
        if (Creature* spike = GetPursuingSpike(bot))
            RefreshKiteStage(bot, spike, *state);

    if (bot->getClass() == CLASS_PALADIN)
        RefreshPaladinDuties(bot, state);

    if (IsAnubarakPickupTank(bot))
        RefreshSubmergeSpot(bot, state);

    if (PlayerbotAI::IsRangedDps(bot) || bot->getClass() == CLASS_DEATH_KNIGHT)
        RefreshDuties(bot, state);

    RefreshStrikeDuties(bot, state);
    if (IsToCDpsBot(bot))
        RefreshDpsFocus(bot, *state);

    RefreshLightJudge(bot, state);
    if (PlayerbotAI::IsHeal(bot))
        RefreshSwarmHeals(botAI, state);

    RefreshBehind(botAI, *state);
}
}
