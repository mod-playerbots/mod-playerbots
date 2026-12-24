/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironHandover.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <list>
#include <vector>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "MimironHazards.h"
#include "MimironState.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidEncounter.h"
#include "Timer.h"
#include "UldEncounterGate.h"
#include "UldHardMode.h"
#include "UldScripts.h"
#include "Unit.h"
#include "Vehicle.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
namespace
{
bool IsMimironMechSpent(Creature const* mech)
{
    return mech && mech->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) &&
           mech->GetHealthPct() < ULDUAR_MIMIRON_SPENT_HEALTH_PCT;
}

MimironHandoverStep ReadMimironHandoverStep(PlayerbotAI* botAI, Player* bot)
{
    if (!IsMimironHardModeActive(botAI) || !BossStateGateLive(botAI, ULD_BOSS_MIMIRON))
        return MimironHandoverStep::None;

    if (bot->FindNearestCreature(NPC_AERIAL_COMMAND_UNIT, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE))
        return MimironHandoverStep::None;

    Creature* leviathanMkII = bot->FindNearestCreature(NPC_LEVIATHAN_MKII, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
    if (!IsMimironMechSpent(leviathanMkII))
        return MimironHandoverStep::None;

    Creature* vx001 = bot->FindNearestCreature(NPC_VX001, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
    if (!vx001)
        return MimironHandoverStep::Hold;

    if (!vx001->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || vx001->GetVehicleBase() ||
        vx001->GetHealthPct() < ULDUAR_MIMIRON_SPENT_HEALTH_PCT)
        return MimironHandoverStep::None;

    if (Vehicle* kit = vx001->GetVehicleKit())
    {
        for (int8 seat : {0, 1})
        {
            Unit* passenger = kit->GetPassenger(seat);
            if (passenger && passenger->GetEntry() == NPC_MIMIRON)
                return MimironHandoverStep::WalkIn;
        }
    }

    return MimironHandoverStep::Late;
}

float PickMimironHoldBearing(PlayerbotAI* botAI)
{
    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);
    float const middle = ULDUAR_MIMIRON_HOLD_OUTER_RADIUS -
                         0.5f * ULDUAR_MIMIRON_HOLD_ROW_STEP * static_cast<float>(ULDUAR_MIMIRON_HOLD_ROWS - 1);

    float bestBearing = 0.0f;
    uint32 bestFire = std::numeric_limits<uint32>::max();
    float bestReach = 0.0f;
    for (uint32 i = 0; i < ULDUAR_MIMIRON_HOLD_BEARINGS; ++i)
    {
        float const bearing = 2.0f * static_cast<float>(M_PI) * static_cast<float>(i) /
                              static_cast<float>(ULDUAR_MIMIRON_HOLD_BEARINGS);
        Position const centre(ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX() + middle * std::cos(bearing),
                              ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY() + middle * std::sin(bearing),
                              ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ());

        uint32 fire = 0;
        for (Position const& flame : hazards.flames)
            if (centre.GetExactDist2d(flame.GetPositionX(), flame.GetPositionY()) <= ULDUAR_MIMIRON_HOLD_CLEAR_RADIUS)
                ++fire;

        float const reach = centre.GetExactDist2d(ULDUAR_MIMIRON_PHASE1_TANK_SPOT);
        if (fire < bestFire || (fire == bestFire && reach < bestReach))
        {
            bestBearing = bearing;
            bestFire = fire;
            bestReach = reach;
        }
    }

    return bestBearing;
}

uint32 MimironPocketRows(uint32 count)
{
    uint32 rows = 1;
    while (rows * rows < count)
        ++rows;

    return rows;
}

Position MimironPocketPoint(Position const& pocket, float depth, float lateral)
{
    float const inward =
        pocket.GetAngle(ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX(), ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY());
    float const side = inward + 0.5f * static_cast<float>(M_PI);
    return Position(pocket.GetPositionX() + depth * std::cos(inward) + lateral * std::cos(side),
                    pocket.GetPositionY() + depth * std::sin(inward) + lateral * std::sin(side),
                    ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ());
}

uint32 CountMimironPocketMembers(Player* bot, Group* group, uint32* index, Position* centroid)
{
    uint32 count = 0;
    float sumX = 0.0f;
    float sumY = 0.0f;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInMap(bot))
            continue;

        if (index && member == bot)
            *index = count;

        sumX += member->GetPositionX();
        sumY += member->GetPositionY();
        ++count;
    }

    if (centroid && count)
        *centroid = Position(sumX / static_cast<float>(count), sumY / static_cast<float>(count),
                             ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ());

    return count;
}

Position PickMimironPocket(PlayerbotAI* botAI, Player* bot)
{
    Position raid = bot->GetPosition();
    uint32 count = 1;
    if (Group* group = bot->GetGroup())
        count = std::max<uint32>(1, CountMimironPocketMembers(bot, group, nullptr, &raid));

    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);
    float const depth = 0.5f * ULDUAR_MIMIRON_HOLD_ROW_STEP * static_cast<float>(MimironPocketRows(count) - 1);

    Position best = ULDUAR_MIMIRON_POCKET_NORTH;
    uint32 bestFire = std::numeric_limits<uint32>::max();
    float bestReach = 0.0f;
    for (Position const* pocket : {&ULDUAR_MIMIRON_POCKET_NORTH, &ULDUAR_MIMIRON_POCKET_SOUTH})
    {
        Position const middle = MimironPocketPoint(*pocket, depth, 0.0f);

        uint32 fire = 0;
        for (Position const& flame : hazards.flames)
            if (middle.GetExactDist2d(flame.GetPositionX(), flame.GetPositionY()) <= ULDUAR_MIMIRON_HOLD_CLEAR_RADIUS)
                ++fire;

        float const reach = middle.GetExactDist2d(raid.GetPositionX(), raid.GetPositionY());
        if (fire < bestFire || (fire == bestFire && reach < bestReach))
        {
            best = *pocket;
            bestFire = fire;
            bestReach = reach;
        }
    }

    return best;
}

MimironPocketHandover ReadMimironPocketHandover(Player* bot, MimironPocketHandover latched)
{
    Creature* aerialCommandUnit =
        bot->FindNearestCreature(NPC_AERIAL_COMMAND_UNIT, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
    if (IsMimironMechSpent(aerialCommandUnit))
        return latched == MimironPocketHandover::ToPhase4 || !aerialCommandUnit->GetVehicleBase()
                   ? MimironPocketHandover::ToPhase4
                   : MimironPocketHandover::None;

    Creature* vx001 = bot->FindNearestCreature(NPC_VX001, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
    if (IsMimironMechSpent(vx001) && !vx001->GetVehicleBase())
        return MimironPocketHandover::ToAerialUnit;

    return MimironPocketHandover::None;
}

bool MimironPocketAddsAlive(Player* bot)
{
    std::list<Creature*> adds;
    bot->GetCreatureListWithEntryInGrid(
        adds, std::vector<uint32>{NPC_EMERGENCY_FIRE_BOT, NPC_JUNK_BOT, NPC_ASSAULT_BOT, NPC_BOMB_BOT},
        ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
    for (Creature* add : adds)
        if (add && add->IsAlive())
            return true;

    return false;
}

bool IsMimironPocketWalkInDue(Player* bot, MimironPocketHandover handover)
{
    if (handover == MimironPocketHandover::ToPhase4)
    {
        Creature* vx001 = bot->FindNearestCreature(NPC_VX001, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
        return vx001 && vx001->GetVehicleBase();
    }

    Creature* aerialCommandUnit =
        bot->FindNearestCreature(NPC_AERIAL_COMMAND_UNIT, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
    Vehicle* kit = aerialCommandUnit ? aerialCommandUnit->GetVehicleKit() : nullptr;
    Unit* pilot = kit ? kit->GetPassenger(0) : nullptr;
    return pilot && pilot->GetEntry() == NPC_MIMIRON;
}

void ResetMimironPocket(MimironHandoverState& state)
{
    state.pocketHandover = MimironPocketHandover::None;
    state.pocketPicked = false;
    state.pocketWalkIn = false;
}

bool HoldMimironPocketForSeeds(MimironHandoverState const& state)
{
    uint32 const since = state.seedSeenMs ? GetMSTimeDiffToNow(state.seedSeenMs) : 0;
    bool const hold = state.seedSeenMs &&
                      since + ULDUAR_MIMIRON_POCKET_SEED_WAIT_MS >= ULDUAR_MIMIRON_SEED_INTERVAL_MS &&
                      since < ULDUAR_MIMIRON_SEED_INTERVAL_MS + ULDUAR_MIMIRON_POCKET_SEED_LATE_MS;

    return hold;
}

MimironHandoverStep ReadMimironOpeningStep(MimironHandoverState const& state, PlayerbotAI* botAI, Player* bot)
{
    if (!IsMimironHardModeActive(botAI) || !BossStateGateLive(botAI, ULD_BOSS_MIMIRON))
        return MimironHandoverStep::None;

    Creature* leviathanMkII = bot->FindNearestCreature(NPC_LEVIATHAN_MKII, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
    if (!leviathanMkII || !leviathanMkII->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) ||
        leviathanMkII->GetHealthPct() < ULDUAR_MIMIRON_SPENT_HEALTH_PCT ||
        bot->FindNearestCreature(NPC_VX001, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE) ||
        bot->FindNearestCreature(NPC_AERIAL_COMMAND_UNIT, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE))
        return MimironHandoverStep::None;

    return state.seedsUp ? MimironHandoverStep::Opening : MimironHandoverStep::Pocket;
}

uint32 MimironPocketBlockSlot(Player* bot, Group* group, Position const& pocket, Position& out, uint32& index)
{
    index = 0;
    uint32 const count = CountMimironPocketMembers(bot, group, &index, nullptr);
    if (count == 0)
        return 0;

    uint32 const rows = MimironPocketRows(count);
    uint32 const perRow = (count + rows - 1) / rows;
    uint32 const row = index / perRow;
    uint32 const inRow = std::min(perRow, count - row * perRow);
    float const lateral =
        (static_cast<float>(index % perRow) - 0.5f * static_cast<float>(inRow - 1)) * ULDUAR_MIMIRON_HOLD_SPACING;

    out = MimironPocketPoint(pocket, static_cast<float>(row) * ULDUAR_MIMIRON_HOLD_ROW_STEP, lateral);
    return count;
}

MimironHandoverStep UpdateMimironPocket(MimironHandoverState& state, PlayerbotAI* botAI, Player* bot)
{
    if (!IsMimironHardModeActive(botAI) || !BossStateGateLive(botAI, ULD_BOSS_MIMIRON))
    {
        ResetMimironPocket(state);
        return MimironHandoverStep::None;
    }

    MimironPocketHandover const handover = ReadMimironPocketHandover(bot, state.pocketHandover);
    if (handover != state.pocketHandover)
    {
        ResetMimironPocket(state);
        state.pocketHandover = handover;
    }

    if (handover == MimironPocketHandover::None || MimironPocketAddsAlive(bot))
        return MimironHandoverStep::None;

    if (state.pocketWalkIn || IsMimironPocketWalkInDue(bot, handover))
    {
        if (!state.pocketPicked)
            return MimironHandoverStep::None;

        if (!state.pocketWalkIn && HoldMimironPocketForSeeds(state))
            return MimironHandoverStep::Pocket;

        state.pocketWalkIn = true;
        return MimironHandoverStep::WalkIn;
    }

    if (!state.pocketPicked)
    {
        state.pocket = PickMimironPocket(botAI, bot);
        state.pocketPicked = true;
    }

    return MimironHandoverStep::Pocket;
}
}

MimironHandoverStep CachedMimironHandoverStep(Player* bot)
{
    MimironState const* state = MimironStateOf(bot);
    if (!state || !state->handover.scanMs ||
        GetMSTimeDiffToNow(state->handover.scanMs) > ULDUAR_MIMIRON_HANDOVER_STALE_MS)
        return MimironHandoverStep::None;

    return state->handover.step;
}

void UpdateMimironHandover(MimironHandoverState& state, PlayerbotAI* botAI, Player* bot)
{
    state.scanMs = getMSTime();

    MimironHandoverStep const opening = ReadMimironOpeningStep(state, botAI, bot);
    if (opening != MimironHandoverStep::None)
    {
        state.step = opening;
        state.picked = false;
        state.pocketHandover = MimironPocketHandover::None;
        state.pocketWalkIn = false;
        state.pocketPicked = true;
        state.pocket = ULDUAR_MIMIRON_POCKET_NORTH;
        return;
    }

    MimironHandoverStep const band = ReadMimironHandoverStep(botAI, bot);
    if (band != MimironHandoverStep::None)
    {
        state.step = band;
        ResetMimironPocket(state);
        if (!state.picked)
        {
            state.bearing = PickMimironHoldBearing(botAI);
            state.picked = true;
        }
        return;
    }

    state.picked = false;
    state.step = UpdateMimironPocket(state, botAI, bot);
}

void UpdateMimironSeedClock(MimironHandoverState& state, PlayerbotAI* botAI, Player* bot)
{
    if (!IsMimironHardModeActive(botAI) || !BossStateGateLive(botAI, ULD_BOSS_MIMIRON))
    {
        state.seedCounter = 0;
        state.seedSeenMs = 0;
        state.seedsUp = false;
        return;
    }

    std::list<Creature*> seeds;
    bot->GetCreatureListWithEntryInGrid(seeds, NPC_FLAMES_INITIAL, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE);
    state.seedsUp = false;
    for (Creature* seed : seeds)
    {
        if (!seed)
            continue;

        state.seedsUp = true;
        if (seed->GetGUID().GetCounter() <= state.seedCounter)
            continue;

        state.seedCounter = seed->GetGUID().GetCounter();
        state.seedSeenMs = getMSTime();
    }
}

void ResetMimironHandover(MimironHandoverState& state)
{
    state.step = MimironHandoverStep::None;
    state.picked = false;
    ResetMimironPocket(state);
}

MimironHandoverStep GetMimironHandoverStep(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot || !IsNearMimironRoom(bot) || GetMimironRingFocus(botAI))
        return MimironHandoverStep::None;

    return CachedMimironHandoverStep(bot);
}

bool GetMimironHoldSlot(Player* bot, Group* group, Position& out, uint32& index, uint32& count)
{
    MimironState const* state = MimironStateOf(bot);
    if (!state || !state->handover.picked)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !member->IsInMap(bot))
            continue;

        if (member == bot)
            index = count;

        ++count;
    }

    if (count == 0)
        return false;

    uint32 const perRow = (count + ULDUAR_MIMIRON_HOLD_ROWS - 1) / ULDUAR_MIMIRON_HOLD_ROWS;
    uint32 const row = index / perRow;
    uint32 const inRow = std::min(perRow, count - row * perRow);
    float const radius = ULDUAR_MIMIRON_HOLD_OUTER_RADIUS - static_cast<float>(row) * ULDUAR_MIMIRON_HOLD_ROW_STEP;
    float const offset = (static_cast<float>(index % perRow) - 0.5f * static_cast<float>(inRow - 1)) *
                         ULDUAR_MIMIRON_HOLD_SPACING / radius;
    float const bearing = Position::NormalizeOrientation(state->handover.bearing + offset);

    out = Position(ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX() + radius * std::cos(bearing),
                   ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY() + radius * std::sin(bearing),
                   ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ());
    return true;
}

bool GetMimironPocketSlot(Player* bot, Group* group, Position& out, uint32& index, uint32& count)
{
    index = 0;
    count = 0;

    MimironState const* state = MimironStateOf(bot);
    if (!state || !state->handover.pocketPicked || !group)
        return false;

    count = MimironPocketBlockSlot(bot, group, state->handover.pocket, out, index);
    return count != 0;
}

bool GetMimironOpeningPocketSlot(PlayerbotAI* botAI, Player* bot, Position& out)
{
    if (!botAI || !bot || !IsMimironHardModeActive(botAI) || BossStateGateLive(botAI, ULD_BOSS_MIMIRON) ||
        !IsInMimironRoom(bot))
        return false;

    Player* master = botAI->GetMaster();
    if (master && master != bot && master->IsInMap(bot) && !IsInMimironRoom(master))
        return false;

    Group* group = bot->GetGroup();
    uint32 index = 0;
    return group && MimironPocketBlockSlot(bot, group, ULDUAR_MIMIRON_POCKET_NORTH, out, index) != 0;
}

bool IsMimironOpeningPocketDue(PlayerbotAI* botAI, Player* bot)
{
    Position slot;
    return GetMimironOpeningPocketSlot(botAI, bot, slot) &&
           bot->GetExactDist2d(slot.GetPositionX(), slot.GetPositionY()) > ULDUAR_MIMIRON_SPREAD_TOLERANCE;
}
}
