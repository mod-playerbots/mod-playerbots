/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakTanks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "AnubarakBurrowers.h"
#include "AnubarakCommon.h"
#include "AnubarakPhases.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "Timer.h"

using namespace EncounterHelpers;
using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr float ANUBARAK_PUSH_DRAG_MARGIN_S = 2.0f;
constexpr uint32 ANUBARAK_PUSH_LIVE_MS = 3000;

constexpr float ANUBARAK_SUBMERGE_SPOT_SEARCH = 40.0f;
constexpr float ANUBARAK_SUBMERGE_SPOT_FLOOR = 40.0f;
constexpr int32 ANUBARAK_SUBMERGE_FAR_SEARCH_LEFT_MS = 40000;
constexpr float ANUBARAK_SUBMERGE_FAR_RINGS[] = {45.0f, 40.0f, 35.0f};
constexpr uint32 ANUBARAK_SUBMERGE_FAR_HEADINGS = 24;
constexpr float ANUBARAK_SUBMERGE_FAR_MIN = 50.0f;
constexpr float ANUBARAK_SUBMERGE_FAR_BAND = 5.0f;
constexpr float ANUBARAK_SUBMERGE_DRAG_SPEED = 3.0f;
constexpr float ANUBARAK_SUBMERGE_DRAG_MARGIN_S = 3.0f;
constexpr float ANUBARAK_SUBMERGE_DRAG_STUN_S = 3.0f;
constexpr float ANUBARAK_SUBMERGE_DRAG_LEAD_S = 18.0f;
constexpr float ANUBARAK_SUBMERGE_DRAG_REACH =
    (ANUBARAK_SUBMERGE_DRAG_LEAD_S - ANUBARAK_SUBMERGE_DRAG_MARGIN_S - ANUBARAK_SUBMERGE_DRAG_STUN_S) *
    ANUBARAK_SUBMERGE_DRAG_SPEED;
constexpr float ANUBARAK_SUBMERGE_CLEARANCES[] = {30.0f, 25.0f, ANUBARAK_SUBMERGE_PATCH_CLEARANCE,
                                                  ANUBARAK_SUBMERGE_PATCH_CLEARANCE_MIN};

constexpr float ANUBARAK_HUMAN_SIDE_REACH = 8.0f;
constexpr float ANUBARAK_HUMAN_SIDE_MARGIN = 4.0f;

constexpr float ANUBARAK_DRAG_STOP_LAG_S = 0.2f;
constexpr float ANUBARAK_DRAG_SPOT_ARRIVE = 1.0f;

constexpr float ANUBARAK_DRAG_DETOUR_TRIGGER = ANUBARAK_TANK_KEEPOUT + 3.0f;
constexpr float ANUBARAK_DRAG_DETOUR_STANDOFF = 12.0f;
constexpr float ANUBARAK_DRAG_STALL_RANGE = 8.0f;
constexpr uint32 ANUBARAK_DRAG_STALL_MS = 5000;

constexpr size_t ANUBARAK_SIDE_TANKS = 2;
constexpr uint8 ANUBARAK_SIDE_TANK_CLASSES[] = {CLASS_PALADIN, CLASS_DEATH_KNIGHT, CLASS_WARRIOR, CLASS_DRUID};

constexpr float ANUBARAK_SUBMERGE_RAID_CLEARANCE = 25.0f;

constexpr float ANUBARAK_DEMORALIZE_RADIUS = 10.0f;

bool BossStillFor(AnubarakState const& state, uint32 now, uint32 ms)
{
    return state.bossStillValid && getMSTimeDiff(state.bossStillMs, now) >= ms;
}

ObjectGuid FlaggedMainTank(Group* group)
{
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        if (slot.flags & MEMBER_FLAG_MAINTANK)
            return slot.guid;

    return ObjectGuid::Empty;
}

ObjectGuid StableMainTankGuid(Group* group)
{
    ObjectGuid const flagged = FlaggedMainTank(group);
    if (!flagged.IsEmpty())
        return flagged;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && IsAnubarakTankPlayer(member))
            return member->GetGUID();
    }

    return ObjectGuid::Empty;
}

uint8 SideTankClassRank(Player* member)
{
    uint8 rank = 0;
    for (uint8 tankClass : ANUBARAK_SIDE_TANK_CLASSES)
    {
        if (member->getClass() == tankClass)
            return rank;

        ++rank;
    }

    return rank;
}

using TankRank = std::pair<std::array<uint8, 4>, ObjectGuid>;

std::vector<ObjectGuid> SortedTanks(std::vector<TankRank>& ranked)
{
    std::stable_sort(ranked.begin(), ranked.end(),
                     [](TankRank const& a, TankRank const& b) { return a.first < b.first; });

    std::vector<ObjectGuid> tanks;
    for (TankRank const& rank : ranked)
        tanks.push_back(rank.second);

    return tanks;
}

bool StandsAtSpot(Player* player, Position const& spot, Position const& otherSpot)
{
    float const dist = Dist2d(player->GetPosition(), spot);
    return dist <= ANUBARAK_HUMAN_SIDE_REACH &&
           dist + ANUBARAK_HUMAN_SIDE_MARGIN <= Dist2d(player->GetPosition(), otherSpot);
}

bool TankWalkClear(Position const& from, Position const& to, std::vector<Position> const& patches)
{
    return std::none_of(patches.begin(), patches.end(), [&](Position const& patch)
                        {
                            return Dist2d(to, patch) < ANUBARAK_TANK_KEEPOUT ||
                                   SegmentDistance2d(from, to, patch) < ANUBARAK_PERMAFROST_SLOW_REACH;
                        });
}

bool AnubarakSideSpots(Player* bot, Position& spot0, Position& spot1)
{
    Creature* side0 = GetAnubarakTankPatch(bot, 0);
    Creature* side1 = GetAnubarakTankPatch(bot, 1);
    if (!side0 && !side1)
        return false;

    spot0 = side0 ? side0->GetPosition() : GetAnubarakTankSpot(bot, 0);
    spot1 = side1 ? side1->GetPosition() : GetAnubarakTankSpot(bot, 1);
    return true;
}

static bool FarSubmergeSpot(Player* bot, Creature* boss, AnubarakState const& state,
                            std::vector<Position> const& patches, Position& out, float& clearanceOut)
{
    if (!state.raidPointValid || !boss)
        return false;

    struct Candidate
    {
        Position pos;
        float fromRaid;
        float fromTank;
    };

    Position const& raid = state.raidPoint;
    std::vector<Candidate> ring;
    for (float radius : ANUBARAK_SUBMERGE_FAR_RINGS)
        for (uint32 i = 0; i < ANUBARAK_SUBMERGE_FAR_HEADINGS; ++i)
        {
            float const angle = 2.0f * static_cast<float>(M_PI) * static_cast<float>(i) /
                                static_cast<float>(ANUBARAK_SUBMERGE_FAR_HEADINGS);
            Position const pos = Offset(ANUBARAK_ROOM_CENTER, {std::cos(angle), std::sin(angle)}, radius);
            if (Dist2d(pos, boss->GetPosition()) <= ANUBARAK_SUBMERGE_DRAG_REACH)
                ring.push_back({pos, Dist2d(pos, raid), Dist2d(pos, bot->GetPosition())});
        }

    std::sort(ring.begin(), ring.end(), [](Candidate const& a, Candidate const& b)
              {
                  int32 const bandA = static_cast<int32>(a.fromRaid / ANUBARAK_SUBMERGE_FAR_BAND);
                  int32 const bandB = static_cast<int32>(b.fromRaid / ANUBARAK_SUBMERGE_FAR_BAND);
                  return bandA != bandB ? bandA > bandB : a.fromTank < b.fromTank;
              });

    for (bool const farFirst : {true, false})
        for (float clearance : ANUBARAK_SUBMERGE_CLEARANCES)
            for (Candidate const& candidate : ring)
            {
                if (farFirst && candidate.fromRaid < ANUBARAK_SUBMERGE_FAR_MIN)
                    break;

                bool const blocked = std::any_of(patches.begin(), patches.end(),
                                                 [&](Position const& patch)
                                                 {
                                                     return Dist2d(candidate.pos, patch) < clearance ||
                                                            SegmentDistance2d(candidate.pos, raid, patch) <
                                                                ANUBARAK_SPIKE_ROUTE_CLEARANCE;
                                                 });
                Position valid;
                if (blocked || !OnFloor(bot, candidate.pos, valid))
                    continue;

                out = valid;
                clearanceOut = clearance;
                return true;
            }

    return false;
}

static bool PushHoldsDrag(AnubarakState const& state, Creature* boss, uint32 now)
{
    if (!state.push || !boss)
        return false;

    float const health = boss->GetHealthPct();
    uint32 const since = getMSTimeDiff(state.pushMs, now);
    float const perS =
        since >= ANUBARAK_PUSH_LIVE_MS ? (state.pushHpPct - health) * IN_MILLISECONDS / since : state.pushPerS;
    float const neededS = perS > 0.0f ? (health - ANUBARAK_PUSH_TARGET_PCT) / perS : -1.0f;
    float const leftS = SurfacedLeftS(state, now);
    if (health <= ANUBARAK_PUSH_TARGET_PCT || (neededS >= 0.0f && neededS + ANUBARAK_PUSH_DRAG_MARGIN_S <= leftS))
        return true;

    return false;
}

constexpr float ANUBARAK_DRAG_PRESTEP_INSIDE[] = {3.0f, 2.0f, 1.0f};

static bool DragPreStep(Player* bot, Creature* boss, Position const& spot, std::vector<Position> const& patches,
                        float chaseStart, Position& out)
{
    std::vector<AnubarakPursuit::Point> points;
    for (Position const& patch : patches)
        points.push_back(ToPoint(patch));

    std::vector<float> radii;
    for (float inside : ANUBARAK_DRAG_PRESTEP_INSIDE)
        radii.push_back(chaseStart - inside);

    for (AnubarakPursuit::Point const& point :
         AnubarakPursuit::DragPreSteps(ToPoint(boss->GetPosition()), ToPoint(bot->GetPosition()), ToPoint(spot), points,
                                       radii, ANUBARAK_TANK_KEEPOUT, ANUBARAK_PERMAFROST_SLOW_REACH))
    {
        Position valid;
        if (OnFloor(bot, Position(point.x, point.y, bot->GetPositionZ()), valid) &&
            Dist2d(valid, boss->GetPosition()) < chaseStart && TankWalkClear(bot->GetPosition(), valid, patches) &&
            TankWalkClear(valid, spot, patches))
        {
            out = valid;
            return true;
        }
    }

    return false;
}
}

ObjectGuid AnubarakMainTank(Player* bot, Group* group, ObjectGuid const& held)
{
    if (!AnubarakHeroic(bot))
        return StableMainTankGuid(group);

    ObjectGuid const flagged = FlaggedMainTank(group);
    Player* holder = flagged.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, flagged);
    if (holder && !GET_PLAYERBOT_AI(holder) && IsAnubarakTankPlayer(holder))
        return flagged;

    Player* kept = held.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, held);
    if (kept && GET_PLAYERBOT_AI(kept))
        return held;

    std::vector<TankRank> ranked;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->IsInMap(bot) && GET_PLAYERBOT_AI(member) &&
            PlayerbotAI::IsTank(member))
            ranked.push_back({{SideTankClassRank(member), !group->IsAssistant(member->GetGUID()), 0, 0},
                              member->GetGUID()});
    }

    if (ranked.empty())
        return StableMainTankGuid(group);

    std::vector<ObjectGuid> const tanks = SortedTanks(ranked);
    return tanks[std::min(ANUBARAK_SIDE_TANKS, tanks.size() - 1)];
}

std::vector<ObjectGuid> RankSideTanks(Player* bot, Group* group, ObjectGuid const& mainTank)
{
    bool const byClass = AnubarakHeroic(bot);
    std::vector<TankRank> ranked;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInMap(bot) || member->GetGUID() == mainTank ||
            !IsAnubarakTankPlayer(member))
            continue;

        PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
        ranked.push_back({{!memberAI, byClass && memberAI && !PlayerbotAI::IsTank(member),
                           byClass ? SideTankClassRank(member) : uint8(0), !group->IsAssistant(member->GetGUID())},
                          member->GetGUID()});
    }

    return SortedTanks(ranked);
}

int8 AnubarakWeakerSide(Player* bot, AnubarakState const& state)
{
    Player* const tanks[2] = {UsableSideTank(bot, state, 0), UsableSideTank(bot, state, 1)};
    if (!tanks[0] || !tanks[1])
        return -1;

    uint8 const ranks[2] = {SideTankClassRank(tanks[0]), SideTankClassRank(tanks[1])};
    return ranks[0] == ranks[1] ? -1 : ranks[0] > ranks[1] ? 0 : 1;
}

uint8 AnubarakSideHeld(Player* bot, AnubarakState const& state, uint8 side)
{
    Player* tank = UsableSideTank(bot, state, side);
    if (!tank)
        return 0;

    uint8 held = 0;
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
        if (burrower->GetVictim() == tank && !burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) &&
            tank->GetExactDist2d(burrower) <= ANUBARAK_SIDE_HELD_REACH)
            ++held;

    return held;
}

AnubarakRangedSide GetAnubarakRangedSide(Player* bot, AnubarakState const& state)
{
    Player* const tanks[2] = {UsableSideTank(bot, state, 0), UsableSideTank(bot, state, 1)};
    uint8 const held[2] = {AnubarakSideHeld(bot, state, 0), AnubarakSideHeld(bot, state, 1)};
    AnubarakRangedSide out;
    std::unordered_map<ObjectGuid, uint8> const& owners = BurrowerOwners(bot, state);
    for (Creature* burrower : ResolveAlive(bot, state.burrowers))
        if (auto const owner = owners.find(burrower->GetGUID());
            owner != owners.end() && !burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            ++out.up[owner->second];

    for (uint8 side = 0; side < 2; ++side)
        out.last[side] = tanks[side] && held[side] < ANUBARAK_BURROWERS_PER_SIDE &&
                         state.waveCount[side] >= ANUBARAK_BURROWERS_PER_SIDE;

    out.more = held[0] != held[1];
    out.side = out.more ? static_cast<int8>(held[0] > held[1] ? 0 : 1) : AnubarakWeakerSide(bot, state);
    return out;
}

int8 HumanOnOtherSpot(Player* bot, ObjectGuid const sides[2], Position const spots[2])
{
    Player* tanks[2];
    for (uint8 side = 0; side < 2; ++side)
        tanks[side] = sides[side].IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, sides[side]);

    for (uint8 side = 0; side < 2; ++side)
    {
        Player* other = tanks[1 - side];
        if (tanks[side] && !GET_PLAYERBOT_AI(tanks[side]) && (!other || GET_PLAYERBOT_AI(other)) &&
            StandsAtSpot(tanks[side], spots[1 - side], spots[side]))
            return static_cast<int8>(side);
    }

    return -1;
}

Creature* GetAnubarakTankPatch(Player* bot, uint8 side)
{
    if (!bot || side > 1)
        return nullptr;

    AnubarakState const* state = StateOf(GET_PLAYERBOT_AI(bot));
    return state ? LatchedTankPatch(bot, *state, side) : nullptr;
}

Position GetAnubarakTankSpot(Player* bot, uint8 side)
{
    AnubarakState const* state = bot && side < 2 ? LatchesOf(bot) : nullptr;
    if (!state)
        return GetAnubarakTankSidePoint(side > 1 ? 0 : side);

    ObjectGuid const held[2] = {state->patch0, state->patch1};
    return SideSpot(*state, ResolveSpheres(bot, *state), held, side);
}

Position GetAnubarakBossAnchor(Player* bot)
{
    Position anchor;
    return GetAnubarakDragAnchor(bot, anchor) ? anchor : ANUBARAK_ROOM_CENTER;
}

Position GetAnubarakPickupStand(Player* bot)
{
    Position anchor;
    if (!GetAnubarakDragAnchor(bot, anchor))
    {
        Position const spot0 = GetAnubarakPrepullSideStand(bot, 0);
        Position const spot1 = GetAnubarakPrepullSideStand(bot, 1);
        anchor = Position((spot0.GetPositionX() + spot1.GetPositionX()) / 2.0f,
                          (spot0.GetPositionY() + spot1.GetPositionY()) / 2.0f, ANUBARAK_ROOM_CENTER.GetPositionZ());
    }

    return Position(anchor.GetPositionX() - ANUBARAK_PICKUP_STAND_OFFSET, anchor.GetPositionY(),
                    anchor.GetPositionZ());
}

Position GetAnubarakPrepullSideStand(Player* bot, uint8 side)
{
    if (!bot || !AnubarakHeroic(bot))
        return GetAnubarakTankSidePoint(side > 1 ? 0 : side);

    std::array<AnubarakPursuit::Point, 2> const spots = HeroicPairSpots();
    AnubarakPursuit::Point const& spot = spots[side > 1 ? 0 : side];
    return Position(spot.x, spot.y, ANUBARAK_ROOM_CENTER.GetPositionZ());
}

bool GetAnubarakDragAnchor(Player* bot, Position& out)
{
    Position spot0;
    Position spot1;
    if (!AnubarakSideSpots(bot, spot0, spot1))
        return false;

    out = Position((spot0.GetPositionX() + spot1.GetPositionX()) / 2.0f,
                   (spot0.GetPositionY() + spot1.GetPositionY()) / 2.0f,
                   (spot0.GetPositionZ() + spot1.GetPositionZ()) / 2.0f);
    return true;
}

std::vector<Position> GetAnubarakDragPoints(Player* bot, Creature* boss)
{
    std::vector<Position> points;
    Position anchor;
    Position spot0;
    Position spot1;
    AnubarakState const* state = boss ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    AnubarakMine* mine = state ? Mine(bot) : nullptr;
    if (!mine || !GetAnubarakDragAnchor(bot, anchor) || !AnubarakSideSpots(bot, spot0, spot1))
        return points;

    points.push_back(anchor);

    uint32 const now = getMSTime();
    if (Dist2d(boss->GetPosition(), anchor) <= ANUBARAK_DRAG_START)
    {
        mine->dragFreeValid = true;
        mine->dragFreeMs = now;
        return points;
    }

    Vec2 along = Delta(spot0, spot1);
    float const length = Length(along);
    if (length >= 1.0f)
    {
        Vec2 normal = {-along.y / length, along.x / length};
        Vec2 const toBoss = Delta(anchor, boss->GetPosition());
        if (normal.x * toBoss.x + normal.y * toBoss.y < 0.0f)
            normal = {-normal.x, -normal.y};

        for (float offset : {4.0f, 7.5f})
            points.push_back(Offset(anchor, normal, offset));
    }

    std::vector<AnubarakPursuit::Point> patches;
    for (Position const& patch : PatchPositions(bot, *state))
        patches.push_back(ToPoint(patch));

    auto const add = [&](std::vector<AnubarakPursuit::Point> const& extra)
    {
        for (AnubarakPursuit::Point const& point : extra)
        {
            Position const pos(point.x, point.y, anchor.GetPositionZ());
            if (Dist2d(pos, ANUBARAK_ROOM_CENTER) <= ANUBARAK_SUBMERGE_SPOT_FLOOR)
                points.push_back(pos);
        }
    };

    AnubarakPursuit::Point const from = ToPoint(boss->GetPosition());
    add(AnubarakPursuit::DragDetours(from, ToPoint(anchor), patches, ANUBARAK_DRAG_DETOUR_TRIGGER,
                                     ANUBARAK_DRAG_DETOUR_STANDOFF, ANUBARAK_TANK_KEEPOUT));

    if (!mine->dragFreeValid || mine->drag.valid)
    {
        mine->dragFreeValid = true;
        mine->dragFreeMs = now;
    }
    else if (getMSTimeDiff(mine->dragFreeMs, now) >= ANUBARAK_DRAG_STALL_MS)
        add(AnubarakPursuit::RingPoints(ToPoint(anchor), ANUBARAK_DRAG_STALL_RANGE, from, patches,
                                        ANUBARAK_TANK_KEEPOUT));

    return points;
}

std::vector<Position> GetAnubarakSubmergeDragPoints(Player* bot, Creature* boss, Position const& spot)
{
    std::vector<Position> points = {spot};
    AnubarakState const* state = boss ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state)
        return points;

    std::vector<AnubarakPursuit::Point> patches;
    for (Position const& patch : PatchPositions(bot, *state))
        patches.push_back(ToPoint(patch));

    float const left = Dist2d(boss->GetPosition(), spot);
    for (AnubarakPursuit::Point const& point :
         AnubarakPursuit::DragDetours(ToPoint(boss->GetPosition()), ToPoint(spot), patches,
                                      ANUBARAK_DRAG_DETOUR_TRIGGER, ANUBARAK_DRAG_DETOUR_STANDOFF,
                                      ANUBARAK_TANK_KEEPOUT))
    {
        Position const pos(point.x, point.y, spot.GetPositionZ());
        if (Dist2d(pos, ANUBARAK_ROOM_CENTER) <= ANUBARAK_SUBMERGE_SPOT_FLOOR && Dist2d(pos, spot) < left)
            points.push_back(pos);
    }

    return points;
}

bool GetAnubarakSubmergeSpot(Player* bot, Position& out)
{
    AnubarakState const* state = bot ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    bool const heroic = state && AnubarakHeroic(bot);
    uint32 const now = getMSTime();
    if (!state || state->phaseValue != AnubarakPhase::Surface ||
        SurfacedLeftMs(*state, now) > (heroic ? ANUBARAK_SUBMERGE_FAR_SEARCH_LEFT_MS : ANUBARAK_SUBMERGE_PREP_LEFT_MS))
        return false;

    std::vector<Position> patches;
    for (Creature* sphere : ResolveAlive(bot, state->spheres))
        if (IsPermafrostPatch(sphere))
            patches.push_back(sphere->GetPosition());

    if (patches.empty() || !state->submergeSpotValid || (heroic && !state->submergeDragStarted))
        return false;

    out = state->submergeSpot;
    return true;
}

void RefreshSubmergeSpot(Player* bot, AnubarakState* state)
{
    bool const heroic = AnubarakHeroic(bot);
    uint32 const now = getMSTime();
    if (state->phaseValue != AnubarakPhase::Surface ||
        SurfacedLeftMs(*state, now) > (heroic ? ANUBARAK_SUBMERGE_FAR_SEARCH_LEFT_MS : ANUBARAK_SUBMERGE_PREP_LEFT_MS))
        return;

    std::vector<Position> patches;
    for (Creature* sphere : ResolveAlive(bot, state->spheres))
        if (IsPermafrostPatch(sphere))
            patches.push_back(sphere->GetPosition());

    if (patches.empty())
        return;

    auto const clear = [&patches](Position const& spot, float clearance)
    {
        return std::none_of(patches.begin(), patches.end(),
                            [&spot, clearance](Position const& patch) { return Dist2d(spot, patch) < clearance; });
    };

    if (!state->submergeSpotValid || !clear(state->submergeSpot, state->submergeSpotClearance))
    {
        auto const onFloor = [](float x, float y)
        { return ANUBARAK_ROOM_CENTER.GetExactDist2d(x, y) <= ANUBARAK_SUBMERGE_SPOT_FLOOR; };

        Position const raid = state->raidPoint;
        auto const offRaid = [&](float x, float y)
        {
            Position const spot(x, y, raid.GetPositionZ());
            return onFloor(x, y) && Dist2d(spot, raid) >= ANUBARAK_SUBMERGE_RAID_CLEARANCE &&
                   std::none_of(patches.begin(), patches.end(), [&](Position const& patch)
                                { return SegmentDistance2d(spot, raid, patch) < ANUBARAK_SPIKE_ROUTE_CLEARANCE; });
        };

        Position prefer = ANUBARAK_ROOM_CENTER;
        std::vector<Position> tankPatches;
        for (uint8 side = 0; side < 2; ++side)
            if (Creature* patch = LatchedTankPatch(bot, *state, side))
                tankPatches.push_back(patch->GetPosition());

        if (!tankPatches.empty())
        {
            Position centroid(0.0f, 0.0f, 0.0f);
            for (Position const& patch : tankPatches)
                centroid.Relocate(centroid.GetPositionX() + patch.GetPositionX() / tankPatches.size(),
                                  centroid.GetPositionY() + patch.GetPositionY() / tankPatches.size());

            Vec2 const away = Delta(centroid, bot->GetPosition());
            float const length = Length(away);
            if (length > 1.0f)
                prefer = Offset(bot->GetPosition(), {away.x / length, away.y / length},
                                ANUBARAK_SUBMERGE_SPOT_SEARCH);
        }

        state->submergeSpotValid = false;
        Position farSpot;
        float farClearance = 0.0f;
        if (heroic && FarSubmergeSpot(bot, GetAnubarak(bot), *state, patches, farSpot, farClearance))
        {
            state->submergeSpotValid = true;
            state->submergeSpot = farSpot;
            state->submergeSpotClearance = farClearance;
        }

        HazardSweepCache cache;
        for (bool const awayFromRaid : {true, false})
        {
            if (state->submergeSpotValid || (awayFromRaid && !state->raidPointValid))
                continue;

            for (float clearance : ANUBARAK_SUBMERGE_CLEARANCES)
            {
                std::vector<HazardCircle> hazards;
                for (Position const& patch : patches)
                    hazards.emplace_back(patch, clearance);

                std::function<bool(float, float)> const accept = awayFromRaid
                                                                     ? std::function<bool(float, float)>(offRaid)
                                                                     : std::function<bool(float, float)>(onFloor);
                Position const spot = FindNearestPositionClearOfHazards(bot, hazards, ANUBARAK_SUBMERGE_SPOT_SEARCH,
                                                                        2.0f, static_cast<float>(M_PI) / 8.0f, &prefer,
                                                                        accept, &cache);
                if (spot == Position())
                    continue;

                state->submergeSpotValid = true;
                state->submergeSpot = spot;
                state->submergeSpotClearance = clearance;
                break;
            }
        }
    }

    if (!state->submergeSpotValid)
        return;

    if (heroic && !state->submergeDragStarted)
    {
        Creature* boss = GetAnubarak(bot);
        float const walkS = boss ? Dist2d(boss->GetPosition(), state->submergeSpot) / ANUBARAK_SUBMERGE_DRAG_SPEED +
                                       ANUBARAK_SUBMERGE_DRAG_MARGIN_S + ANUBARAK_SUBMERGE_DRAG_STUN_S
                                 : 0.0f;
        if (SurfacedLeftS(*state, now) >= std::min(ANUBARAK_SUBMERGE_DRAG_LEAD_S, walkS) ||
            PushHoldsDrag(*state, boss, now))
            return;

        state->submergeDragStarted = true;
    }
}

AnubarakDragLeg GetAnubarakDragLeg(Player* bot, Creature* boss, Position const& point, bool submerge)
{
    AnubarakDragLeg leg;
    AnubarakState const* state = bot && boss ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    AnubarakMine* mine = state ? Mine(bot) : nullptr;
    if (!mine)
        return leg;

    DragLegLatch& latch = mine->drag;
    if (latch.valid && latch.tank != bot->GetGUID())
        latch = DragLegLatch();

    if (boss->GetVictim() != bot)
    {
        latch = DragLegLatch();
        return leg;
    }

    uint32 const now = getMSTime();
    if (latch.valid && Dist2d(boss->GetPosition(), latch.point) <= ANUBARAK_DRAG_DONE)
    {
        latch = DragLegLatch();
        return leg;
    }

    if (latch.valid && latch.preStep)
    {
        if (latch.bossMoved || getMSTimeDiff(latch.plannedMs, now) >= ANUBARAK_DRAG_LEG_MS)
            latch = DragLegLatch();
        else if (bot->GetExactDist2d(latch.preStepSpot.GetPositionX(), latch.preStepSpot.GetPositionY()) >
                 ANUBARAK_DRAG_SPOT_ARRIVE)
        {
            leg.step = AnubarakDragStep::Walk;
            leg.tankSpot = latch.preStepSpot;
            leg.preStep = true;
            return leg;
        }
        else
        {
            latch.preStep = false;
            latch.plannedMs = now;
        }
    }

    if (latch.valid)
    {
        bool const onSpot = bot->GetExactDist2d(latch.tankSpot.GetPositionX(), latch.tankSpot.GetPositionY()) <=
                            ANUBARAK_DRAG_SPOT_ARRIVE;
        if (onSpot && !latch.arrived)
        {
            latch.arrived = true;
            latch.arrivedMs = now;
        }

        bool const followed =
            latch.bossMoved || (latch.arrived && getMSTimeDiff(latch.arrivedMs, now) >= ANUBARAK_DRAG_SETTLE_MS);
        bool const settled = followed && BossStillFor(*state, now, ANUBARAK_DRAG_SETTLE_MS);
        if (!settled && getMSTimeDiff(latch.plannedMs, now) < ANUBARAK_DRAG_LEG_MS)
        {
            leg.step = onSpot ? AnubarakDragStep::Settle : AnubarakDragStep::Walk;
            leg.tankSpot = latch.tankSpot;
            return leg;
        }

        latch = DragLegLatch();
    }

    float const start = submerge ? ANUBARAK_DRAG_DONE : ANUBARAK_DRAG_START;
    float const toPoint = Dist2d(boss->GetPosition(), point);
    if (toPoint <= start || !BossStillFor(*state, now, ANUBARAK_DRAG_SETTLE_MS))
        return leg;

    float const bossSpeed = boss->GetSpeed(MOVE_RUN);
    float const botSpeed = bot->GetSpeed(MOVE_RUN_BACK);
    if (bossSpeed <= 0.0f || botSpeed <= 0.0f)
        return leg;

    float const chaseStart = boss->GetCombatReach() + bot->GetCombatReach() + CONTACT_DISTANCE;
    float const speedRatio = bossSpeed / botSpeed;
    float const stopLag = bossSpeed * ANUBARAK_DRAG_STOP_LAG_S;
    float const lead = chaseStart + std::max(toPoint - stopLag, 0.0f) / speedRatio;

    Vec2 dir = Delta(boss->GetPosition(), point);
    dir = {dir.x / toPoint, dir.y / toPoint};
    Position const spot = ValidateFloorPoint(bot, Offset(boss->GetPosition(), dir, lead));
    if (Dist2d(spot, boss->GetPosition()) <= chaseStart)
        return leg;

    std::vector<Position> const patches = PatchPositions(bot, *state);
    bool const spotClear = std::none_of(patches.begin(), patches.end(), [&spot](Position const& patch)
                                        { return Dist2d(spot, patch) < ANUBARAK_TANK_KEEPOUT; });
    Position preStep;
    bool const cutOff = !TankWalkClear(bot->GetPosition(), spot, patches);
    if (!spotClear || (cutOff && !DragPreStep(bot, boss, spot, patches, chaseStart, preStep)))
        return leg;

    latch.valid = true;
    latch.tank = bot->GetGUID();
    latch.point = point;
    latch.tankSpot = spot;
    latch.preStep = cutOff;
    latch.preStepSpot = preStep;
    latch.plannedMs = now;
    if (cutOff)
    {
        leg.step = AnubarakDragStep::Walk;
        leg.tankSpot = preStep;
        leg.preStep = true;
        return leg;
    }

    bool const onSpot = bot->GetExactDist2d(latch.tankSpot.GetPositionX(), latch.tankSpot.GetPositionY()) <=
                        ANUBARAK_DRAG_SPOT_ARRIVE;
    if (onSpot)
    {
        latch.arrived = true;
        latch.arrivedMs = now;
    }

    leg.step = onSpot ? AnubarakDragStep::Settle : AnubarakDragStep::Walk;
    leg.tankSpot = latch.tankSpot;
    return leg;
}

bool IsAnubarakDragInFlight(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!InToCInstance(bot))
        return false;

    AnubarakMine const* mine = MineOf(bot);
    if (!mine || !mine->drag.valid || mine->drag.tank != bot->GetGUID() ||
        getMSTimeDiff(mine->drag.plannedMs, getMSTime()) >= ANUBARAK_DRAG_LEG_MS)
        return false;

    Creature* boss = GetAnubarak(bot);
    return boss && boss->GetVictim() == bot && Dist2d(boss->GetPosition(), mine->drag.point) > ANUBARAK_DRAG_DONE;
}

bool GetAnubarakTankStepOut(Player* bot, Creature* boss, Position& out)
{
    AnubarakState const* state = bot && boss ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state)
        return false;

    std::vector<Position> const patches = PatchPositions(bot, *state);
    bool const inside = UnitOnPermafrost(bot) ||
                        std::any_of(patches.begin(), patches.end(), [bot](Position const& patch)
                                    { return Dist2d(bot->GetPosition(), patch) < ANUBARAK_PERMAFROST_SLOW_REACH; });
    if (!inside)
        return false;

    std::vector<HazardCircle> hazards;
    for (Position const& patch : patches)
        hazards.emplace_back(patch, ANUBARAK_TANK_KEEPOUT);

    Position const bossPos = boss->GetPosition();
    float const reach = boss->GetCombatReach() + bot->GetCombatReach();
    auto const nearHim = [&bossPos, reach](float x, float y) { return bossPos.GetExactDist2d(x, y) <= reach; };

    HazardSweepCache cache;
    Position spot = FindNearestPositionClearOfHazards(bot, hazards, ANUBARAK_TANK_STEP_SEARCH, 1.5f,
                                                      static_cast<float>(M_PI) / 8.0f, &bossPos, nearHim, &cache);
    if (spot == Position())
        spot = FindNearestPositionClearOfHazards(bot, hazards, ANUBARAK_TANK_STEP_SEARCH, 1.5f,
                                                 static_cast<float>(M_PI) / 8.0f, &bossPos, {}, &cache);

    if (spot == Position())
        return false;

    out = spot;
    return true;
}

bool AnubarakTankPatchLatched(Player* bot)
{
    return GetAnubarakTankPatch(bot, 0) || GetAnubarakTankPatch(bot, 1);
}

bool AnubarakTauntWouldSteal(PlayerbotAI* botAI)
{
    if (!botAI || !AnubarakEngaged(botAI))
        return false;

    Player* bot = botAI->GetBot();
    Creature* boss = GetAnubarak(bot);
    if (!boss || botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() != boss)
        return false;

    Unit* victim = boss->GetVictim();
    if (!victim || victim == bot)
        return false;

    Player* holder = victim->ToPlayer();
    return holder && IsAnubarakTankPlayer(holder);
}

AnubarakPrepullTanks GetAnubarakPrepullTanks(Player* bot)
{
    AnubarakPrepullTanks tanks;
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!group)
        return tanks;

    ObjectGuid const mainTank = AnubarakMainTank(bot, group, ObjectGuid::Empty);
    std::vector<ObjectGuid> const sides = RankSideTanks(bot, group, mainTank);
    for (size_t side = 0; side < 2 && side < sides.size(); ++side)
        tanks.side[side] = sides[side];

    Position const points[2] = {GetAnubarakTankSidePoint(0), GetAnubarakTankSidePoint(1)};
    if (HumanOnOtherSpot(bot, tanks.side, points) >= 0)
        std::swap(tanks.side[0], tanks.side[1]);

    Player* main = mainTank.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, mainTank);
    tanks.pickup = main && main->IsAlive() ? mainTank : FirstBotSideTank(bot, tanks.side);
    return tanks;
}

bool AnubarakSwarmTankDefensiveDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AnubarakEngaged(botAI) || GetAnubarakPhase(botAI) != AnubarakPhase::Swarm)
        return false;

    Creature* boss = GetAnubarak(bot);
    return boss && boss->GetVictim() == bot && NextTankDefensive(botAI, bot);
}

bool AnubarakMainTankHoldsBoss(PlayerbotAI* botAI, Player* bot)
{
    return AnubarakEngaged(botAI) && IsAnubarakPickupTank(bot) && IsAnubarakSurfaced(GetAnubarakPhase(botAI));
}

Creature* GetAnubarakDemoralizeTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->getClass() != CLASS_WARRIOR || !bot->IsAlive() || !IsAnubarakTankPlayer(bot) ||
        !AnubarakEngaged(botAI) || bot->HasAura(SPELL_MARK))
        return nullptr;

    AnubarakState const* state = StateOf(botAI);
    uint32 const spell = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "demoralizing shout")->Get();
    if (!state || !ReadyInstant(bot, spell))
        return nullptr;

    auto const due = [bot](Creature* creature)
    {
        return creature && creature->GetVictim() == bot && !creature->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) &&
               bot->IsWithinMeleeRange(creature) &&
               creature->GetMaxNegativeAuraModifier(SPELL_AURA_MOD_ATTACK_POWER) >= 0;
    };
    AliveCreatures const burrowers = ResolveAlive(bot, state->burrowers);
    Creature* target = GetAnubarak(bot);
    auto const pick = std::find_if(burrowers.begin(), burrowers.end(), due);
    if (pick != burrowers.end())
        target = *pick;
    else if (!due(target))
        return nullptr;

    int8 const side = GetAnubarakBurrowerTankSide(bot);
    std::unordered_map<ObjectGuid, uint8> const& owners = BurrowerOwners(bot, *state);
    auto const pulls = [&](Creature* burrower)
    {
        if (burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) ||
            Dist2d(bot->GetPosition(), burrower->GetPosition()) >
                ANUBARAK_DEMORALIZE_RADIUS + burrower->GetCombatReach())
            return false;

        auto const owner = owners.find(burrower->GetGUID());
        if (owner != owners.end() && static_cast<int8>(owner->second) == side)
            return false;

        Unit* victim = burrower->GetVictim();
        Player* holder = victim ? victim->ToPlayer() : nullptr;
        return !holder || !IsAnubarakTankPlayer(holder) || !burrower->IsWithinMeleeRange(holder);
    };
    return std::any_of(burrowers.begin(), burrowers.end(), pulls) ? nullptr : target;
}
}
