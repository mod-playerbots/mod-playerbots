/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IcehowlBreath.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "IcehowlCharge.h"
#include "IcehowlState.h"
#include "JormungarsPools.h"
#include "Map.h"
#include "NorthrendBeastsState.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "Timer.h"

namespace ToCNorthrendBeasts
{
namespace
{
constexpr uint32 BREATH_ROSTER_INTERVAL_MS = 1000;
constexpr float BREATH_POOL_STEP = 1.0f;
constexpr float BEARING_EPSILON_DEG = 0.001f;

float DegToRad(float degrees) { return degrees * static_cast<float>(M_PI) / 180.0f; }

float AngleBetween(float lhs, float rhs)
{
    return std::fabs(std::remainder(lhs - rhs, 2.0f * static_cast<float>(M_PI)));
}

float BreathStepDeg(Unit* icehowl)
{
    float cone = ICEHOWL_BREATH_DEFAULT_CONE_DEG;
    uint32 const breath = sSpellMgr->GetSpellIdForDifficulty(SPELL_ARCTIC_BREATH, icehowl);
    if (SpellCone const* row = sSpellMgr->GetSpellCone(breath))
        if (row->cone_degrees > 0)
            cone = static_cast<float>(row->cone_degrees);

    return cone / 2.0f + ICEHOWL_SPREAD_MARGIN_DEG;
}

BreathBearing const* FindBearing(IcehowlBreathState const& state, int32 step)
{
    for (BreathBearing const& bearing : state.bearings)
        if (bearing.step == step)
            return &bearing;

    return nullptr;
}

BreathMember const* FindMember(IcehowlBreathState const& state, ObjectGuid const& guid)
{
    for (BreathMember const& member : state.roster)
        if (member.guid == guid)
            return &member;

    return nullptr;
}

float BearingAngle(IcehowlBreathState const& state, int32 step)
{
    return state.anchor + DegToRad(static_cast<float>(step) * state.stepDeg);
}

float PoolCut(std::vector<EncounterHelpers::HazardCircle> const& pools, float x, float y, float angle)
{
    float const dx = std::cos(angle);
    float const dy = std::sin(angle);
    float cut = std::numeric_limits<float>::max();
    for (EncounterHelpers::HazardCircle const& pool : pools)
    {
        float const ox = pool.first.GetPositionX() - x;
        float const oy = pool.first.GetPositionY() - y;
        float const along = ox * dx + oy * dy;
        float const across2 = ox * ox + oy * oy - along * along;
        float const radius2 = pool.second * pool.second;
        if (ox * ox + oy * oy <= radius2 || along <= 0.0f || across2 >= radius2)
            continue;

        cut = std::min(cut, along - std::sqrt(radius2 - across2));
    }

    return cut;
}

bool InPool(std::vector<EncounterHelpers::HazardCircle> const& pools, float x, float y)
{
    return std::any_of(pools.begin(), pools.end(), [x, y](EncounterHelpers::HazardCircle const& pool)
                       { return pool.first.GetExactDist2d(x, y) < pool.second; });
}

float RoomLeft(IcehowlBreathState const& state, BreathBearing const& bearing, Unit* icehowl)
{
    float const angle = BearingAngle(state, bearing.step);
    float const drift = (icehowl->GetPositionX() - state.spot.GetPositionX()) * std::cos(angle) +
                        (icehowl->GetPositionY() - state.spot.GetPositionY()) * std::sin(angle);
    return std::min(bearing.room - drift, PoolCut(state.pools, icehowl->GetPositionX(), icehowl->GetPositionY(), angle));
}

bool RoomRanShort(IcehowlBreathState const& state, Unit* icehowl)
{
    return std::any_of(state.bearings.begin(), state.bearings.end(),
                       [&state, icehowl](BreathBearing const& bearing)
                       {
                           float const minRoom =
                               bearing.meleeOnly ? ICEHOWL_SPREAD_MELEE_ROOM : ICEHOWL_SPREAD_MIN_ROOM;
                           return RoomLeft(state, bearing, icehowl) < minRoom;
                       });
}

bool InMeleeArc(IcehowlBreathState const& state, int32 step)
{
    return static_cast<float>(std::abs(step)) * state.stepDeg <= ICEHOWL_SPREAD_MELEE_ARC_DEG + BEARING_EPSILON_DEG;
}

bool CanSeat(IcehowlBreathState const& state, BreathRole role, BreathBearing const& bearing)
{
    return role == BreathRole::Melee ? InMeleeArc(state, bearing.step) : !bearing.meleeOnly;
}

void ProbeBearings(Player* bot, Map* map, IcehowlBreathState& state)
{
    state.bearings.clear();

    float const step = state.stepDeg;
    uint32 const wanted =
        2 * static_cast<uint32>(std::floor(ICEHOWL_SPREAD_HALF_ARC_DEG / step + BEARING_EPSILON_DEG)) + 1;
    int32 const reach = static_cast<int32>(
        std::floor((180.0f - step - ICEHOWL_SPREAD_RELATCH_TURN_DEG) / step + BEARING_EPSILON_DEG));

    float const sx = state.spot.GetPositionX();
    float const sy = state.spot.GetPositionY();
    float const sz = state.spot.GetPositionZ();
    uint32 full = 0;
    for (int32 i = 0; i <= 2 * reach && full < wanted; ++i)
    {
        int32 const k = (i % 2) ? (i + 1) / 2 : -(i / 2);
        float const angle = BearingAngle(state, k);
        float x = sx + ICEHOWL_SPREAD_PROBE * std::cos(angle);
        float y = sy + ICEHOWL_SPREAD_PROBE * std::sin(angle);
        float z = sz;

        float const wall =
            map->CheckCollisionAndGetValidCoords(bot, sx, sy, sz, x, y, z) ? std::hypot(x - sx, y - sy) : 0.0f;
        float const room = std::min(wall, PoolCut(state.pools, sx, sy, angle));
        if (room >= ICEHOWL_SPREAD_MIN_ROOM)
        {
            state.bearings.push_back({k, room, false});
            ++full;
        }
        else if (room >= ICEHOWL_SPREAD_MELEE_ROOM && InMeleeArc(state, k))
            state.bearings.push_back({k, room, true});
    }
}

void LatchBreath(Player* bot, Map* map, Unit* icehowl, float front, IcehowlBreathState& state)
{
    state.latched = true;
    state.spot = icehowl->GetPosition();
    state.front = front;
    state.anchor = Position::NormalizeOrientation(front + static_cast<float>(M_PI));
    state.stepDeg = BreathStepDeg(icehowl);
    ProbeBearings(bot, map, state);
    state.dealDirty = true;
}

BreathRole RoleOf(Player* member)
{
    if (PlayerbotAI::IsHeal(member))
        return BreathRole::Healer;

    return PlayerbotAI::IsRanged(member) ? BreathRole::Ranged : BreathRole::Melee;
}

bool CanHoldBearing(Player* member, uint32 instanceId)
{
    return member && member->IsInWorld() && member->IsAlive() &&
           member->GetMapId() == TRIAL_OF_THE_CRUSADER_MAP_ID && member->GetInstanceId() == instanceId &&
           GET_PLAYERBOT_AI(member) && !IsBeastsTank(member);
}

void RebuildRoster(Player* bot, IcehowlBreathState& state, uint32 now)
{
    state.roster.clear();
    uint32 const instanceId = bot->GetInstanceId();
    auto const add = [&state, instanceId](Player* member)
    {
        if (CanHoldBearing(member, instanceId))
            state.roster.push_back({member->GetGUID(), RoleOf(member)});
    };

    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            add(ref->GetSource());
    }
    else
        add(bot);

    std::sort(state.roster.begin(), state.roster.end(),
              [](BreathMember const& lhs, BreathMember const& rhs)
              {
                  if (lhs.role != rhs.role)
                      return lhs.role < rhs.role;

                  return lhs.guid < rhs.guid;
              });

    for (auto it = state.slots.begin(); it != state.slots.end();)
    {
        if (FindMember(state, it->first))
            ++it;
        else
            it = state.slots.erase(it);
    }

    state.rosterMs = now;
    state.rosterValid = true;
    state.dealDirty = true;
}

void DealBreath(IcehowlBreathState& state)
{
    size_t const count = state.bearings.size();
    if (!count)
        return;

    std::vector<uint32> occupants(count, 0);
    std::vector<uint32> healers(count, 0);
    auto const seat = [&occupants, &healers](size_t index, BreathRole role)
    {
        ++occupants[index];
        if (role == BreathRole::Healer)
            ++healers[index];
    };

    size_t const members = state.roster.size();
    std::vector<size_t> seats(members, count);
    for (size_t i = 0; i < members; ++i)
    {
        BreathMember const& member = state.roster[i];
        auto const slot = state.slots.find(member.guid);
        if (slot == state.slots.end())
            continue;

        auto const kept = std::find_if(state.bearings.begin(), state.bearings.end(),
                                       [&slot](BreathBearing const& bearing) { return bearing.step == slot->second; });
        if (kept != state.bearings.end() && CanSeat(state, member.role, *kept))
        {
            seats[i] = static_cast<size_t>(kept - state.bearings.begin());
            seat(seats[i], member.role);
        }
        else
            state.slots.erase(slot);
    }

    for (size_t i = members; i-- > 0;)
    {
        if (seats[i] == count)
            continue;

        BreathRole const role = state.roster[i].role;
        uint32 emptiest = std::numeric_limits<uint32>::max();
        for (size_t index = 0; index < count; ++index)
            if (CanSeat(state, role, state.bearings[index]))
                emptiest = std::min(emptiest, occupants[index]);

        if (occupants[seats[i]] < emptiest + 2)
            continue;

        --occupants[seats[i]];
        if (role == BreathRole::Healer)
            --healers[seats[i]];

        state.slots.erase(state.roster[i].guid);
        seats[i] = count;
    }

    std::vector<BreathMember const*> unseated;
    for (size_t i = 0; i < members; ++i)
        if (seats[i] == count)
            unseated.push_back(&state.roster[i]);

    float const stepDeg = state.stepDeg;
    auto const healerKey = [&](size_t index)
    {
        int32 const k = state.bearings[index].step;
        float const offBearing =
            std::fabs(static_cast<float>(std::abs(k)) * stepDeg - ICEHOWL_SPREAD_HEALER_BEARING_DEG);
        return std::make_tuple(healers[index], offBearing, occupants[index], k);
    };
    auto const otherKey = [&](size_t index)
    {
        int32 const k = state.bearings[index].step;
        return std::make_tuple(occupants[index], std::abs(k), k);
    };

    for (BreathMember const* member : unseated)
    {
        bool const healer = member->role == BreathRole::Healer;
        size_t best = count;
        for (size_t index = 0; index < count; ++index)
        {
            if (!CanSeat(state, member->role, state.bearings[index]))
                continue;

            if (best == count || (healer ? healerKey(index) < healerKey(best) : otherKey(index) < otherKey(best)))
                best = index;
        }

        if (best == count)
            continue;

        state.slots[member->guid] = state.bearings[best].step;
        seat(best, member->role);
    }
}

BreathSpread ReadBreathSpread(PlayerbotAI* botAI, Unit* icehowl, IcehowlBreathState& state, uint32 now,
                              Unit*& victim)
{
    if (icehowl->isMoving())
    {
        state.lastMovingMs = now;
        state.movedSeen = true;
    }

    Creature* creature = icehowl->ToCreature();
    if (!creature || creature->GetReactState() == REACT_PASSIVE)
        return BreathSpread::Off;

    if (GetBeastsStageMask(botAI) != BEASTS_STAGE_ICEHOWL)
        return BreathSpread::Off;

    Position start;
    Position end;
    if (IcehowlChargeLatched(botAI, start, end))
        return BreathSpread::Off;

    if (Aura const* daze = icehowl->GetAura(SPELL_STAGGERED_DAZE))
        if (daze->GetDuration() > ICEHOWL_SPREAD_DAZE_LEAD_MS)
            return BreathSpread::Daze;

    victim = icehowl->GetVictim();
    if (!victim || !victim->ToPlayer())
        return BreathSpread::Off;

    if (state.movedSeen && getMSTimeDiff(state.lastMovingMs, now) < ICEHOWL_SPREAD_SETTLE_MS)
    {
        state.victimOut = false;
        return state.latched ? BreathSpread::Moving : BreathSpread::Off;
    }

    if (icehowl->IsWithinMeleeRange(victim))
    {
        state.victimOut = false;
        return BreathSpread::Up;
    }

    if (!state.latched)
        return BreathSpread::Off;

    if (!state.victimOut)
    {
        state.victimOut = true;
        state.victimOutMs = now;
    }

    return getMSTimeDiff(state.victimOutMs, now) < ICEHOWL_SPREAD_VICTIM_GRACE_MS ? BreathSpread::Grace
                                                                                  : BreathSpread::Off;
}

void TurnBreathOff(IcehowlBreathState& state)
{
    state.active = false;
    state.latched = false;
    state.victimOut = false;
}

void SetSpread(IcehowlBreathState& state, BreathSpread spread) { state.spread = spread; }
}

void RefreshBreath(PlayerbotAI* botAI, Player* bot, Map* map, IcehowlBreathState& state)
{
    uint32 const now = getMSTime();
    if (state.memoValid && state.memoMs == now)
        return;

    state.memoMs = now;
    state.memoValid = true;

    Unit* icehowl = GetEngagedBeast(botAI, NorthrendBeast::Icehowl);
    if (!icehowl)
    {
        state.slots.clear();
        state.rosterValid = false;
        state.movedSeen = false;
        TurnBreathOff(state);
        SetSpread(state, BreathSpread::Off);
        return;
    }

    state.pools = GetSlimePoolCircles(botAI, WORM_POOL_SOON_TICKS, WORM_POOL_CLEARANCE_PAD);
    Unit* victim = nullptr;
    BreathSpread const spread = ReadBreathSpread(botAI, icehowl, state, now, victim);
    SetSpread(state, spread);
    if (spread == BreathSpread::Off || spread == BreathSpread::Daze)
    {
        TurnBreathOff(state);
        return;
    }

    if (spread == BreathSpread::Up)
    {
        float const front = icehowl->GetAngle(victim);
        if (!state.latched || icehowl->GetExactDist2d(state.spot) > ICEHOWL_SPREAD_RELATCH_MOVE ||
            AngleBetween(front, state.front) > DegToRad(ICEHOWL_SPREAD_RELATCH_TURN_DEG) ||
            RoomRanShort(state, icehowl))
            LatchBreath(bot, map, icehowl, front, state);
    }

    if (state.bearings.empty())
    {
        state.active = false;
        return;
    }

    if (!state.rosterValid || getMSTimeDiff(state.rosterMs, now) >= BREATH_ROSTER_INTERVAL_MS)
        RebuildRoster(bot, state, now);

    if (state.dealDirty)
    {
        DealBreath(state);
        state.dealDirty = false;
    }

    state.active = true;
}

namespace
{
BreathBearing const* SlotOf(IcehowlBreathState const& state, ObjectGuid const& guid)
{
    if (!state.active)
        return nullptr;

    auto const slot = state.slots.find(guid);
    return slot != state.slots.end() ? FindBearing(state, slot->second) : nullptr;
}

bool ResolveBreathStand(PlayerbotAI* botAI, Player* bot, IcehowlBreathState const& state,
                        IcehowlBreathStand& stand, int32& step)
{
    BreathBearing const* bearing = SlotOf(state, bot->GetGUID());
    BreathMember const* member = FindMember(state, bot->GetGUID());
    Unit* icehowl = GetEngagedBeast(botAI, NorthrendBeast::Icehowl);
    if (!bearing || !member || !icehowl)
        return false;

    float bandMin = ICEHOWL_SPREAD_MELEE_MIN;
    float bandMax = ICEHOWL_SPREAD_MELEE_MAX;
    stand.trigger = ICEHOWL_SPREAD_MELEE_TRIGGER;
    stand.arrive = ICEHOWL_SPREAD_MELEE_ARRIVE;
    if (member->role == BreathRole::Healer)
    {
        bandMin = ICEHOWL_SPREAD_HEALER_MIN;
        bandMax = ICEHOWL_SPREAD_HEALER_MAX;
        stand.trigger = ICEHOWL_SPREAD_TRIGGER;
        stand.arrive = ICEHOWL_SPREAD_ARRIVE;
    }
    else if (member->role == BreathRole::Ranged)
    {
        bandMin = ICEHOWL_SPREAD_RANGED_MIN;
        bandMax = ICEHOWL_SPREAD_RANGED_MAX;
        stand.trigger = ICEHOWL_SPREAD_TRIGGER;
        stand.arrive = ICEHOWL_SPREAD_ARRIVE;
    }

    float const top = std::min(bandMax, RoomLeft(state, *bearing, icehowl) - 1.0f);
    if (top < bandMin)
        return false;

    float distance = std::clamp(bot->GetExactDist2d(icehowl), bandMin, top);
    float const angle = BearingAngle(state, bearing->step);
    float const hx = icehowl->GetPositionX();
    float const hy = icehowl->GetPositionY();

    if (InPool(state.pools, hx + distance * std::cos(angle), hy + distance * std::sin(angle)))
    {
        bool found = false;
        float best = distance;
        for (float candidate = bandMin; candidate <= top; candidate += BREATH_POOL_STEP)
        {
            if (InPool(state.pools, hx + candidate * std::cos(angle), hy + candidate * std::sin(angle)))
                continue;

            if (!found || std::fabs(candidate - distance) < std::fabs(best - distance))
                best = candidate;

            found = true;
        }

        if (!found)
            return false;

        distance = best;
    }

    stand.spot = Position(hx + distance * std::cos(angle), hy + distance * std::sin(angle), icehowl->GetPositionZ());
    stand.icehowl = icehowl->GetPosition();
    stand.bearing = angle;
    stand.bandMin = bandMin;
    stand.bandMax = top;
    step = bearing->step;
    return true;
}
}

float IcehowlBreathStepDeg(Unit* anyUnitOnMap) { return BreathStepDeg(anyUnitOnMap); }

bool GetIcehowlBreathStand(PlayerbotAI* botAI, IcehowlBreathStand& stand)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot)
        return false;

    IcehowlBreathState const* state = BreathStateOf(botAI);
    int32 step = 0;
    return state && state->spread != BreathSpread::Moving && ResolveBreathStand(botAI, bot, *state, stand, step);
}

bool IsOnIcehowlBreathStand(IcehowlBreathStand const& stand, float x, float y, float degrees, float yards)
{
    float const dx = x - stand.icehowl.GetPositionX();
    float const dy = y - stand.icehowl.GetPositionY();
    float const distance = std::hypot(dx, dy);
    if (distance < stand.bandMin - yards || distance > stand.bandMax + yards)
        return false;

    return AngleBetween(std::atan2(dy, dx), stand.bearing) <= DegToRad(degrees);
}

bool HasIcehowlBreathSlot(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    IcehowlBreathState const* state = bot ? BreathStateOf(botAI) : nullptr;
    return state && SlotOf(*state, bot->GetGUID());
}
}
