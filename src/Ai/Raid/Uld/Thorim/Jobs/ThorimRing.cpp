/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimRing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

#include "EncounterHelpers.h"
#include "Group.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "ThorimBlizzard.h"
#include "ThorimLightning.h"
#include "ThorimStands.h"
#include "ThorimState.h"
#include "Timer.h"

using namespace EncounterHelpers;

namespace UldThorim
{
namespace
{
bool TakesMeleeSlot(Player* member)
{
    return member && !TakesRangedSpot(member) && !PlayerbotAI::IsTank(member);
}

float RingAnchorBearing(Unit* boss)
{
    float const x =
        (ULDUAR_THORIM_PHASE2_TANK_SPOT.GetPositionX() + ULDUAR_THORIM_PHASE2_OFFTANK_SPOT.GetPositionX()) / 2.0f;
    float const y =
        (ULDUAR_THORIM_PHASE2_TANK_SPOT.GetPositionY() + ULDUAR_THORIM_PHASE2_OFFTANK_SPOT.GetPositionY()) / 2.0f;
    return std::atan2(y - boss->GetPositionY(), x - boss->GetPositionX());
}

float SlotBearing(float anchor, uint8 slot)
{
    static std::array<float, ULDUAR_THORIM_MELEE_SLOTS> const offsets = {
        ULDUAR_THORIM_RING_SIDE_SLOT_BEARING, static_cast<float>(M_PI),
        2.0f * static_cast<float>(M_PI) - ULDUAR_THORIM_RING_SIDE_SLOT_BEARING};

    return Position::NormalizeOrientation(anchor + offsets[std::min<uint8>(slot, ULDUAR_THORIM_MELEE_SLOTS - 1)]);
}

float RingSlotPointsApart(ThorimEncounterState const& state, uint8 first, uint8 second)
{
    float const delta = AbsAngleDelta(state.ringSlots[first].composed, state.ringSlots[second].composed);
    return 2.0f * ULDUAR_THORIM_MELEE_RING_RADIUS * std::sin(delta / 2.0f);
}

Position RingSlotPoint(ThorimEncounterState const& state, Unit* boss, uint8 slot)
{
    float const bearing = state.ringSlots[slot].composed;
    return Position(boss->GetPositionX() + std::cos(bearing) * ULDUAR_THORIM_MELEE_RING_RADIUS,
                    boss->GetPositionY() + std::sin(bearing) * ULDUAR_THORIM_MELEE_RING_RADIUS, boss->GetPositionZ());
}

bool RingBodyBridgesChain(Player* bot, Unit* boss, Position const& spot)
{
    Group* group = bot->GetGroup();
    ThorimEncounterState const* state = ThorimStateOf(bot);
    uint8 ownSlot = 0;
    if (!group || !state || !state->ringLatched || !MeleeSlotOf(bot, ownSlot) ||
        bot->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) <= ULDUAR_THORIM_RING_CHAIN_MIN_STEP)
        return false;

    float const jump = ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + ULDUAR_THORIM_RING_CHAIN_MARGIN;
    bool bridged = false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member == bot || !MemberCounts(member, bot->GetInstanceId()) || !member->IsInWorld() ||
            member->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
            continue;

        uint8 slot = 0;
        bool const ringBody = MeleeSlotOf(member, slot);
        if (ringBody && slot == ownSlot)
            continue;

        float const clearance = jump + bot->GetCombatReach() + member->GetCombatReach();
        float const apart = ringBody ? RingSlotPointsApart(*state, ownSlot, slot) : member->GetExactDist(spot);
        if (apart <= clearance)
            return false;

        if (bot->IsWithinDist(member, jump) ||
            (ringBody && bot->GetExactDist2d(RingSlotPoint(*state, boss, slot)) <= clearance))
            bridged = true;
    }

    return bridged;
}

void RingStepChainBodies(Player* bot, Unit* boss, std::vector<HazardCircle>& slots, std::vector<HazardCircle>& camp)
{
    Group* group = bot->GetGroup();
    ThorimEncounterState const* state = ThorimStateOf(bot);
    uint8 ownSlot = 0;
    if (!group || !state || !state->ringLatched || !MeleeSlotOf(bot, ownSlot))
        return;

    float const jump = ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + ULDUAR_THORIM_RING_CHAIN_MARGIN + bot->GetCombatReach();
    std::array<bool, ULDUAR_THORIM_MELEE_SLOTS> pointAdded{};
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member == bot || !MemberCounts(member, bot->GetInstanceId()) || !member->IsInWorld() ||
            member->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
            continue;

        float const clearance = jump + member->GetCombatReach();
        uint8 slot = 0;
        if (!MeleeSlotOf(member, slot))
        {
            if (!PlayerbotAI::IsTank(member))
                camp.emplace_back(member->GetPosition(), clearance);

            continue;
        }

        if (slot == ownSlot)
            continue;

        slots.emplace_back(member->GetPosition(), clearance);
        if (pointAdded[slot])
            continue;

        pointAdded[slot] = true;
        slots.emplace_back(RingSlotPoint(*state, boss, slot), clearance);
    }
}

uint8 RingJumpGroupBit(Player* member, bool ringBody, uint8 slot)
{
    if (ringBody && slot < ULDUAR_THORIM_MELEE_SLOTS)
        return static_cast<uint8>(1u << slot);

    return static_cast<uint8>(1u << (PlayerbotAI::IsTank(member) ? ULDUAR_THORIM_MELEE_SLOTS
                                                                  : ULDUAR_THORIM_MELEE_SLOTS + 1));
}

uint8 RingJumpGroups(Player* bot, Unit* boss, Position const& spot, bool slotPoints)
{
    Group* group = bot->GetGroup();
    ThorimEncounterState const* state = ThorimStateOf(bot);
    uint8 ownSlot = 0;
    if (!group || !state || !state->ringLatched || !MeleeSlotOf(bot, ownSlot))
        return 0;

    float const jump = ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + ULDUAR_THORIM_RING_CHAIN_MARGIN + bot->GetCombatReach();
    uint8 groups = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member == bot || !MemberCounts(member, bot->GetInstanceId()) || !member->IsInWorld() ||
            member->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
            continue;

        uint8 slot = 0;
        bool const ringBody = MeleeSlotOf(member, slot);
        if (ringBody && slot == ownSlot)
            continue;

        float const clearance = jump + member->GetCombatReach();
        if (member->GetExactDist2d(&spot) <= clearance ||
            (slotPoints && ringBody && RingSlotPoint(*state, boss, slot).GetExactDist2d(&spot) <= clearance))
            groups |= RingJumpGroupBit(member, ringBody, slot);
    }

    return groups;
}

bool RingSpotBeatsTheDeadband(PlayerbotAI* botAI, Player* bot, Position const& spot)
{
    bool spotInCone = false;
    Unit* boss = GetThorim(botAI);
    if (boss)
    {
        if (Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL))
        {
            float const coneBearing = BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY());
            spotInCone =
                InLightningChargeCone(BearingFromBoss(boss, spot.GetPositionX(), spot.GetPositionY()), coneBearing);
            if (!spotInCone &&
                InLightningChargeCone(BearingFromBoss(boss, bot->GetPositionX(), bot->GetPositionY()), coneBearing))
                return true;
        }
    }

    bool standingInOne = false;
    for (Position const& zone : ThorimBlizzardSpots(bot))
    {
        if (zone.GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) < ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE)
            return false;

        if (zone.GetExactDist2d(bot->GetPositionX(), bot->GetPositionY()) < ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE)
            standingInOne = true;
    }

    return standingInOne || (!spotInCone && boss && RingBodyBridgesChain(bot, boss, spot));
}

std::array<bool, ULDUAR_THORIM_MELEE_SLOTS> RingSlotsHeld(Player* bot)
{
    std::array<bool, ULDUAR_THORIM_MELEE_SLOTS> held{};
    Group* group = bot->GetGroup();
    if (!group)
        return held;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        uint8 slot = 0;
        if (MemberCounts(member, bot->GetInstanceId()) && member->IsInWorld() &&
            member->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD && MeleeSlotOf(member, slot) &&
            slot < ULDUAR_THORIM_MELEE_SLOTS)
            held[slot] = true;
    }

    return held;
}

bool RingBearingSeparated(float candidate, uint8 slot, std::array<float, ULDUAR_THORIM_MELEE_SLOTS> const& taken,
                          std::array<bool, ULDUAR_THORIM_MELEE_SLOTS> const& held, float anchor)
{
    if (AbsAngleDelta(candidate, anchor) < ULDUAR_THORIM_RING_SLOT_SEPARATION)
        return false;

    for (uint8 other = 0; other < ULDUAR_THORIM_MELEE_SLOTS; ++other)
        if (other != slot && held[other] &&
            AbsAngleDelta(candidate, taken[other]) < ULDUAR_THORIM_RING_SLOT_SEPARATION)
            return false;

    return true;
}

float RingPointTankClearance(Unit* boss, float bearing)
{
    float const x = boss->GetPositionX() + std::cos(bearing) * ULDUAR_THORIM_MELEE_RING_RADIUS;
    float const y = boss->GetPositionY() + std::sin(bearing) * ULDUAR_THORIM_MELEE_RING_RADIUS;
    return std::min(ULDUAR_THORIM_PHASE2_TANK_SPOT.GetExactDist2d(x, y),
                    ULDUAR_THORIM_PHASE2_OFFTANK_SPOT.GetExactDist2d(x, y));
}

void RelatchRingAnchor(ThorimEncounterState& state, Unit* boss)
{
    Unit* const victim = boss->GetVictim();
    Player* const holder = victim ? victim->ToPlayer() : nullptr;
    if (boss->isMoving() || !holder || !PlayerbotAI::IsTank(holder))
        return;

    float const tankClearance = ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + 2.0f * DEFAULT_COMBAT_REACH;
    float const anchor = RingAnchorBearing(boss);
    float held = std::numeric_limits<float>::max();
    float fresh = std::numeric_limits<float>::max();
    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
    {
        held = std::min(held, RingPointTankClearance(boss, state.ringSlots[slot].latched));
        fresh = std::min(fresh, RingPointTankClearance(boss, SlotBearing(anchor, slot)));
    }

    if (held >= tankClearance || fresh < held + ULDUAR_THORIM_RING_ANCHOR_GAIN)
        return;

    std::array<uint8, ULDUAR_THORIM_MELEE_SLOTS> order{};
    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
        order[slot] = slot;

    std::array<uint8, ULDUAR_THORIM_MELEE_SLOTS> best = order;
    float bestWorst = std::numeric_limits<float>::max();
    float bestTotal = std::numeric_limits<float>::max();
    do
    {
        float worst = 0.0f;
        float total = 0.0f;
        for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
        {
            float const turn = AbsAngleDelta(state.ringSlots[slot].composed, SlotBearing(anchor, order[slot]));
            worst = std::max(worst, turn);
            total += turn;
        }

        if (worst < bestWorst || (worst <= bestWorst && total < bestTotal))
        {
            best = order;
            bestWorst = worst;
            bestTotal = total;
        }
    } while (std::next_permutation(order.begin(), order.end()));

    state.ringAnchor = anchor;
    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
    {
        state.ringSlots[slot].latched = SlotBearing(anchor, best[slot]);
        state.ringSlots[slot].composed = state.ringSlots[slot].latched;
    }

    std::vector<ObjectGuid> const arrived(state.ringArrived.begin(), state.ringArrived.end());
    for (ObjectGuid const& guid : arrived)
        state.ringArrived.erase(guid);
}

void ComposeRingSeparated(ThorimEncounterState& state, Unit* orb, float coneBearing, float step,
                          std::array<float, ULDUAR_THORIM_MELEE_SLOTS> const& previous,
                          std::array<bool, ULDUAR_THORIM_MELEE_SLOTS> const& held)
{
    float const anchor = state.ringAnchor;
    float const span = 2.0f * static_cast<float>(M_PI) - 2.0f * ULDUAR_THORIM_RING_SLOT_SEPARATION;
    std::vector<float> offsets;
    for (uint32 tick = 0; static_cast<float>(tick) * step <= span; ++tick)
    {
        float const offset = ULDUAR_THORIM_RING_SLOT_SEPARATION + static_cast<float>(tick) * step;
        if (!orb || !InLightningChargeCone(Position::NormalizeOrientation(anchor + offset), coneBearing))
            offsets.push_back(offset);
    }

    std::vector<uint8> order;
    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
        if (held[slot])
            order.push_back(slot);

    if (order.empty())
        return;

    std::sort(order.begin(), order.end(),
              [&state, anchor](uint8 first, uint8 second)
              {
                  return Position::NormalizeOrientation(state.ringSlots[first].latched - anchor) <
                         Position::NormalizeOrientation(state.ringSlots[second].latched - anchor);
              });

    auto const turn = [&state, anchor](uint8 slot, float offset)
    { return AbsAngleDelta(Position::NormalizeOrientation(anchor + offset), state.ringSlots[slot].latched); };
    auto const drift = [&previous, anchor](uint8 slot, float offset)
    { return AbsAngleDelta(Position::NormalizeOrientation(anchor + offset), previous[slot]); };
    auto const after = [&offsets](size_t index)
    {
        return static_cast<size_t>(
            std::lower_bound(offsets.begin(), offsets.end(), offsets[index] + ULDUAR_THORIM_RING_SLOT_SEPARATION) -
            offsets.begin());
    };

    float const tie = 0.0001f;
    float bestWorst = std::numeric_limits<float>::max();
    float bestTotal = std::numeric_limits<float>::max();
    float bestDrift = std::numeric_limits<float>::max();
    std::array<size_t, ULDUAR_THORIM_MELEE_SLOTS> picks{};
    std::array<size_t, ULDUAR_THORIM_MELEE_SLOTS> best{};
    bool found = false;
    auto const search = [&](auto const& self, size_t depth, size_t from, float worst, float total, float moved) -> void
    {
        if (depth == order.size())
        {
            bool const better =
                worst < bestWorst - tie ||
                (worst <= bestWorst + tie &&
                 (total < bestTotal - tie || (total <= bestTotal + tie && moved < bestDrift)));
            if (!better)
                return;

            bestWorst = worst;
            bestTotal = total;
            bestDrift = moved;
            best = picks;
            found = true;
            return;
        }

        if (depth >= picks.size())
            return;

        for (size_t index = from; index < offsets.size(); ++index)
        {
            float const turned = turn(order[depth], offsets[index]);
            float const deeper = std::max(worst, turned);
            if (deeper > bestWorst + tie)
                continue;

            picks[depth] = index;
            self(self, depth + 1, after(index), deeper, total + turned, moved + drift(order[depth], offsets[index]));
        }
    };
    search(search, 0, 0, 0.0f, 0.0f, 0.0f);

    if (!found)
        return;

    for (size_t depth = 0; depth < order.size(); ++depth)
        state.ringSlots[order[depth]].composed = Position::NormalizeOrientation(anchor + offsets[best[depth]]);
}

void SolveRingBearings(ThorimEncounterState& state, PlayerbotAI* botAI, Unit* boss)
{
    if (!state.ringLatched)
    {
        state.ringAnchor = RingAnchorBearing(boss);
        for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
        {
            state.ringSlots[slot].latched = SlotBearing(state.ringAnchor, slot);
            state.ringSlots[slot].composed = state.ringSlots[slot].latched;
        }

        state.ringLatched = true;
    }

    Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
    ObjectGuid const orbGuid = orb ? orb->GetGUID() : ObjectGuid::Empty;

    if (orbGuid == state.ringOrb && state.ringSolveMs &&
        GetMSTimeDiffToNow(state.ringSolveMs) < ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS)
        return;

    state.ringOrb = orbGuid;
    state.ringSolveMs = getMSTime();

    RelatchRingAnchor(state, boss);

    float const coneBearing = orb ? BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY()) : 0.0f;
    std::array<bool, ULDUAR_THORIM_MELEE_SLOTS> const held = RingSlotsHeld(botAI->GetBot());

    std::array<float, ULDUAR_THORIM_MELEE_SLOTS> taken{};
    std::array<float, ULDUAR_THORIM_MELEE_SLOTS> previous{};
    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
    {
        taken[slot] = state.ringSlots[slot].latched;
        previous[slot] = state.ringSlots[slot].composed;
    }

    float const step = 0.0349f;
    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
    {
        float const base = state.ringSlots[slot].latched;

        int8 const firstWay =
            Position::NormalizeOrientation(state.ringSlots[slot].composed - base) > float(M_PI) ? -1 : 1;

        float answer = base;
        bool found = false;
        for (uint8 relax = 0; relax < 2 && !found; ++relax)
        {
            for (uint8 tick = 0; tick <= 90 && !found; ++tick)
            {
                for (int8 turn = 0; turn < 2; ++turn)
                {
                    float const candidate = Position::NormalizeOrientation(
                        base + static_cast<float>((turn ? -firstWay : firstWay) * tick) * step);

                    bool ok = !orb || !InLightningChargeCone(candidate, coneBearing);
                    if (ok && relax < 1)
                        ok = RingBearingSeparated(candidate, slot, taken, held, state.ringAnchor);

                    if (ok)
                    {
                        answer = candidate;
                        found = true;
                        break;
                    }

                    if (!tick)
                        break;
                }
            }
        }

        taken[slot] = answer;
        state.ringSlots[slot].composed = answer;
    }

    for (uint8 slot = 0; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
    {
        if (held[slot] && !RingBearingSeparated(taken[slot], slot, taken, held, state.ringAnchor))
        {
            ComposeRingSeparated(state, orb, coneBearing, step, previous, held);
            return;
        }
    }
}

static bool RingWalkCrossesLitCone(PlayerbotAI* botAI, Player* bot, Position const& spot)
{
    Unit* boss = GetThorim(botAI);
    Unit* orb = boss ? ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL) : nullptr;
    if (!orb)
        return false;

    float const coneBearing = BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY());
    float const bearing = BearingFromBoss(boss, bot->GetPositionX(), bot->GetPositionY());
    float const stepEdge = ULDUAR_THORIM_LIGHTNING_CHARGE_CONE_ANGLE / 2.0f + ULDUAR_THORIM_CONE_STEP_MARGIN;
    if (AbsAngleDelta(bearing, coneBearing) <= stepEdge)
        return false;

    bool const insideRingLine = InLightningChargeCone(bearing, coneBearing);
    float const dx = spot.GetPositionX() - bot->GetPositionX();
    float const dy = spot.GetPositionY() - bot->GetPositionY();
    uint32 const samples =
        static_cast<uint32>(std::sqrt(dx * dx + dy * dy) / ULDUAR_THORIM_RING_CONE_WALK_SAMPLE) + 1;
    for (uint32 i = 1; i <= samples; ++i)
    {
        float const t = static_cast<float>(i) / static_cast<float>(samples);
        float const sample = BearingFromBoss(boss, bot->GetPositionX() + dx * t, bot->GetPositionY() + dy * t);
        bool const entered = insideRingLine ? AbsAngleDelta(sample, coneBearing) <= stepEdge
                                            : InLightningChargeCone(sample, coneBearing);
        if (entered)
            return true;
    }

    return false;
}

static bool ThorimReleaseRingChainHold(ThorimRingChainHold& hold)
{
    if (hold.waiting)
    {
        hold.waiting = false;
        hold.released = true;
    }

    return false;
}
}

void EnsureMeleeSlot(ThorimEncounterState& state, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
    {
        state.meleeSlots[bot->GetGUID()] = 0;
        return;
    }

    uint32 const instanceId = bot->GetInstanceId();

    std::unordered_set<ObjectGuid> present;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();

        if (HoldsFormationSlot(member, instanceId) && TakesMeleeSlot(member))
            present.insert(member->GetGUID());
    }

    for (auto itr = state.meleeSlots.begin(); itr != state.meleeSlots.end();)
        itr = present.count(itr->first) ? std::next(itr) : state.meleeSlots.erase(itr);

    if (state.meleeSlots.count(bot->GetGUID()))
        return;

    std::array<uint8, ULDUAR_THORIM_MELEE_SLOTS> load = {};
    for (auto const& assignment : state.meleeSlots)
        if (assignment.second < ULDUAR_THORIM_MELEE_SLOTS)
            ++load[assignment.second];

    uint8 chosen = 0;
    for (uint8 slot = 1; slot < ULDUAR_THORIM_MELEE_SLOTS; ++slot)
        if (load[slot] < load[chosen])
            chosen = slot;

    state.meleeSlots[bot->GetGUID()] = chosen;
}

bool MeleeSlotOf(Player* bot, uint8& slot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state)
        return false;

    auto const itr = state->meleeSlots.find(bot->GetGUID());
    if (itr == state->meleeSlots.end())
        return false;

    slot = itr->second;
    return true;
}

bool RingPoint(Player* bot, Unit* boss, float bearing, Position& out)
{
    float x = boss->GetPositionX() + std::cos(bearing) * ULDUAR_THORIM_MELEE_RING_RADIUS;
    float y = boss->GetPositionY() + std::sin(bearing) * ULDUAR_THORIM_MELEE_RING_RADIUS;
    float z = bot->GetMapWaterOrGroundLevel(x, y, boss->GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = boss->GetPositionZ();

    bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                                                   x, y, z, false);

    Position const candidate(x, y, z);
    if (boss->GetDistance(candidate) > boss->GetMeleeRange(bot))
        return false;

    out = candidate;
    return true;
}

void UpdateThorimRing(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot)
{
    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD || !ThorimPhase2Active(botAI) ||
        ResolveThorimPhase2Role(botAI, bot) != ThorimPhase2Role::MeleeRing)
        return;

    Unit* boss = GetThorim(botAI);
    if (!boss)
        return;

    EnsureMeleeSlot(state, bot);
    SolveRingBearings(state, botAI, boss);
}

float RingSlotBearing(Player* bot, Unit* boss, uint8 slot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->ringLatched || slot >= ULDUAR_THORIM_MELEE_SLOTS)
        return SlotBearing(RingAnchorBearing(boss), slot);

    return state->ringSlots[slot].composed;
}

bool StaticMeleeSpot(Unit* boss, uint8 slot, Position& out)
{
    static Position const* const spots[ULDUAR_THORIM_MELEE_SLOTS] = {
        &ULDUAR_THORIM_PHASE2_MELEE1_SPOT, &ULDUAR_THORIM_PHASE2_MELEE2_SPOT, &ULDUAR_THORIM_PHASE2_MELEE3_SPOT};

    if (slot >= ULDUAR_THORIM_MELEE_SLOTS)
        return false;

    Position const& spot = *spots[slot];
    if (boss->GetDistance(spot) > ULDUAR_THORIM_MELEE_RING_RADIUS + ULDUAR_THORIM_RING_ARRIVE_TOLERANCE)
        return false;

    out = spot;
    return true;
}

bool ThorimRingWantsMove(PlayerbotAI* botAI, Player* bot, Position const& spot)
{
    if (!bot)
        return false;

    bool const coneHold = RingWalkCrossesLitCone(botAI, bot, spot);
    if (coneHold)
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);

    float const tolerance = state && state->ringArrived.count(bot->GetGUID())
                                ? ULDUAR_THORIM_RING_REPOSITION_TOLERANCE
                                : ULDUAR_THORIM_RING_ARRIVE_TOLERANCE;

    return bot->GetDistance(spot) > tolerance || RingSpotBeatsTheDeadband(botAI, bot, spot);
}

void ThorimTickChainLightning(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    if (!ThorimPhase2Active(botAI))
        return;

    Unit* boss = GetThorim(botAI);
    if (!boss)
        return;

    Player* bot = botAI->GetBot();
    ThorimNoteChainLightning(state, boss);

    auto const hold = state.mine.find(bot->GetGUID());
    if (hold != state.mine.end() && hold->second.chainHold.waiting &&
        (hold->second.chainHold.litMs != state.lightningOrbLitMs || !ThorimChainWaitDue(state, boss)))
        ThorimReleaseRingChainHold(hold->second.chainHold);
}

bool ThorimRingChainWait(PlayerbotAI* botAI, Player* bot, Position const& destination)
{
    if (!ThorimRingMeleeOnFloor(botAI, bot))
        return false;

    Unit* boss = GetThorim(botAI);
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!boss || !state || !state->lightningOrbLitMs)
        return false;

    ThorimRingChainHold& hold = Mine(bot).chainHold;
    if (hold.litMs != state->lightningOrbLitMs)
        hold = {state->lightningOrbLitMs, false, false};

    if (hold.released || !ThorimChainWaitDue(*state, boss) ||
        bot->GetExactDist2d(&destination) <= ULDUAR_THORIM_RING_CHAIN_MIN_STEP ||
        bot->HasAura(SPELL_SIF_BLIZZARD_ZONE_10) || bot->HasAura(SPELL_SIF_BLIZZARD_ZONE_25))
        return ThorimReleaseRingChainHold(hold);

    if (!hold.waiting &&
        !(RingJumpGroups(bot, boss, destination, true) & ~RingJumpGroups(bot, boss, *bot, false)))
        return false;

    Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
    if (orb &&
        InLightningChargeCone(BearingFromBoss(boss, bot->GetPositionX(), bot->GetPositionY()),
                              BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY())) &&
        !ThorimWalkBeatsCone(bot, destination, ThorimChainWaitSetOff(*state, boss)))
        return ThorimReleaseRingChainHold(hold);

    hold.waiting = true;
    return true;
}

bool ThorimRingWaitingOnChain(PlayerbotAI* botAI, Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    ThorimMine const* mine = MineOf(bot);
    if (!state || !mine)
        return false;

    return mine->chainHold.waiting && mine->chainHold.litMs == state->lightningOrbLitMs &&
           ThorimChainWaitDue(*state, GetThorim(botAI));
}

bool ThorimKillingSpreeHeld(PlayerbotAI* botAI, Player* bot)
{
    if (!ThorimRingMeleeOnFloor(botAI, bot))
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->lightningOrbLastLitMs)
        return true;

    uint32 const sinceLitMs = GetMSTimeDiffToNow(state->lightningOrbLastLitMs);
    return sinceLitMs < ULDUAR_THORIM_KILLING_SPREE_OPEN_MS || sinceLitMs > ULDUAR_THORIM_KILLING_SPREE_CLOSE_MS;
}

bool ThorimMeleeRingSettled(PlayerbotAI* botAI, Player* bot)
{
    if (!bot || GetThorimPhase2Role(botAI, bot) != ThorimPhase2Role::MeleeRing)
        return false;

    if (!ThorimPhase2Active(botAI))
        return false;

    if (bot->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD)
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && (state->ringArrived.count(bot->GetGUID()) || state->ringStepped.count(bot->GetGUID()) ||
                     ThorimRingWaitingOnChain(botAI, bot));
}

bool ThorimRingMeleeOnFloor(PlayerbotAI* botAI, Player* bot)
{
    return bot && bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD && ThorimPhase2Active(botAI) &&
           GetThorimPhase2Role(botAI, bot) == ThorimPhase2Role::MeleeRing;
}

bool ThorimRingBlizzardCovered(Player* bot, Position const& ringPoint)
{
    if (!bot)
        return false;

    bool const covered = ThorimSpotUnderBlizzard(bot, ringPoint) || ThorimRingBlizzardAhead(bot, ringPoint) ||
                         (bot->GetExactDist2d(&ringPoint) > ULDUAR_THORIM_RING_ARRIVE_TOLERANCE &&
                          !ThorimSpotUnderBlizzard(bot, *bot) && ThorimWalkUnderBlizzard(bot, *bot, ringPoint));

    ThorimNoteRingCovered(bot, covered);
    return covered;
}

bool ThorimRingBlizzardStep(PlayerbotAI* botAI, Player* bot, Position& out)
{
    if (!ThorimRingMeleeOnFloor(botAI, bot))
        return false;

    Unit* boss = GetThorim(botAI);
    if (!boss)
        return false;

    Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
    float const coneBearing = orb ? BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY()) : 0.0f;
    auto const outOfCone = [boss, orb, coneBearing](float x, float y)
    { return !orb || !InLightningChargeCone(BearingFromBoss(boss, x, y), coneBearing); };

    bool const clearHere = !ThorimSpotUnderBlizzard(bot, *bot) && !ThorimRingBlizzardAhead(bot, *bot) &&
                           outOfCone(bot->GetPositionX(), bot->GetPositionY());
    if (clearHere && !ThorimRingSteppedOut(botAI, bot))
        return false;

    Position ring;
    if (!TryGetThorimPhase2Spot(botAI, bot, ThorimPhase2Role::MeleeRing, ring) || !ThorimRingBlizzardCovered(bot, ring))
        return false;

    auto const clearOf = [](std::vector<HazardCircle> const& bodies, float x, float y)
    {
        for (HazardCircle const& body : bodies)
            if (body.first.GetExactDist2d(x, y) <= body.second)
                return false;

        return true;
    };

    std::vector<HazardCircle> otherSlots;
    std::vector<HazardCircle> camp;
    RingStepChainBodies(bot, boss, otherSlots, camp);
    if (clearHere && clearOf(otherSlots, bot->GetPositionX(), bot->GetPositionY()))
        return false;

    std::vector<Position> const zones = ThorimBlizzardSpots(bot);
    std::vector<HazardCircle> circles;
    circles.reserve(zones.size());
    for (Position const& zone : zones)
        circles.emplace_back(zone, ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE);

    float const tankClearance = ULDUAR_THORIM_CHAIN_LIGHTNING_JUMP + 2.0f * DEFAULT_COMBAT_REACH;
    std::vector<std::pair<Position, Position>> const pathAhead = ThorimBlizzardPathAhead(bot);

    struct StepPass
    {
        float radius;
        bool pastRing;
        bool clearOfTanks;
        bool clearOfSlots;
        bool clearOfCamp;
        bool clearOfPath;
    };

    auto const clearOfPath = [&pathAhead](float x, float y)
    {
        Position const spot(x, y, 0.0f);
        for (std::pair<Position, Position> const& leg : pathAhead)
            if (ThorimSegmentDistance2d(spot, leg.first, leg.second) < ULDUAR_THORIM_RING_BLIZZARD_CLEARANCE)
                return false;

        return true;
    };

    float const stepRadius = ULDUAR_THORIM_RING_BLIZZARD_STEP_RADIUS;
    float const lastRadius = ULDUAR_THORIM_RING_BLIZZARD_LAST_STEP_RADIUS;
    HazardSweepCache cache;
    for (StepPass const pass : {StepPass{lastRadius, true, true, true, true, true},
                                StepPass{lastRadius, true, true, true, false, true},
                                StepPass{lastRadius, true, true, false, false, true},
                                StepPass{lastRadius, true, false, false, false, true},
                                StepPass{stepRadius, true, true, true, true, false},
                                StepPass{stepRadius, true, true, true, false, false},
                                StepPass{stepRadius, true, true, false, false, false},
                                StepPass{stepRadius, true, false, false, false, false},
                                StepPass{lastRadius, false, false, false, false, false}})
    {
        if ((pass.clearOfCamp && camp.empty()) || (pass.clearOfSlots && !pass.clearOfCamp && otherSlots.empty()) ||
            (pass.clearOfPath && pathAhead.empty()) || (clearHere && !pass.clearOfSlots))
            continue;

        auto const accept = [botAI, bot, boss, pass, tankClearance, &outOfCone, &clearOf, &clearOfPath, &otherSlots,
                             &camp](float x, float y)
        {
            if (x < ULDUAR_THORIM_ARENA_BOX_MIN_X || x > ULDUAR_THORIM_ARENA_BOX_MAX_X ||
                y < ULDUAR_THORIM_ARENA_BOX_MIN_Y || y > ULDUAR_THORIM_ARENA_BOX_MAX_Y || !outOfCone(x, y) ||
                ThorimRingBlizzardAhead(bot, Position(x, y, 0.0f)))
                return false;

            if (pass.pastRing && boss->GetExactDist2d(x, y) < ULDUAR_THORIM_MELEE_RING_RADIUS)
                return false;

            if ((pass.clearOfSlots && !clearOf(otherSlots, x, y)) || (pass.clearOfCamp && !clearOf(camp, x, y)) ||
                (pass.clearOfPath && !clearOfPath(x, y)))
                return false;

            if (RingWalkCrossesLitCone(botAI, bot, Position(x, y, 0.0f)))
                return false;

            return !pass.clearOfTanks ||
                   (ULDUAR_THORIM_PHASE2_TANK_SPOT.GetExactDist2d(x, y) >= tankClearance &&
                    ULDUAR_THORIM_PHASE2_OFFTANK_SPOT.GetExactDist2d(x, y) >= tankClearance);
        };

        Position const spot = FindNearestPositionClearOfHazards(bot, circles, pass.radius, ULDUAR_THORIM_SWEEP_STEP,
                                                                ULDUAR_THORIM_SWEEP_ANGLE_STEP, &ring, accept, &cache);
        if (spot != Position())
        {
            out = spot;
            return true;
        }
    }

    if (!orb || clearHere)
        return false;

    float const halfWidth = ULDUAR_THORIM_LIGHTNING_CHARGE_CONE_ANGLE / 2.0f + ULDUAR_THORIM_CONE_STEP_MARGIN;
    auto const clearOfLitCone = [boss, coneBearing, halfWidth](float x, float y)
    { return AbsAngleDelta(BearingFromBoss(boss, x, y), coneBearing) > halfWidth; };

    if (clearOfLitCone(bot->GetPositionX(), bot->GetPositionY()))
        return false;

    auto const coneExit = [&clearOfLitCone](float x, float y)
    {
        return x >= ULDUAR_THORIM_ARENA_BOX_MIN_X && x <= ULDUAR_THORIM_ARENA_BOX_MAX_X &&
               y >= ULDUAR_THORIM_ARENA_BOX_MIN_Y && y <= ULDUAR_THORIM_ARENA_BOX_MAX_Y && clearOfLitCone(x, y);
    };

    for (float const zoneClearance : {ULDUAR_THORIM_BLIZZARD_ZONE_REACH, 0.0f})
    {
        for (HazardCircle& circle : circles)
            circle.second = zoneClearance;

        Position const spot =
            FindNearestPositionClearOfHazards(bot, circles, lastRadius, ULDUAR_THORIM_SWEEP_STEP,
                                              ULDUAR_THORIM_SWEEP_ANGLE_STEP, &ring, coneExit, &cache);
        if (spot != Position())
        {
            out = spot;
            return true;
        }
    }

    return false;
}

bool ThorimRingSteppedOut(PlayerbotAI* botAI, Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state && state->ringStepped.count(bot->GetGUID()) &&
           bot->GetPositionZ() <= ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD && ThorimPhase2Active(botAI);
}
}
