/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironHandover.h"
#include "Creature.h"
#include "MimironHazards.h"
#include "MimironSpread.h"
#include "MimironWedge.h"
#include "RaidEncounter.h"
#include "UldEncounterGate.h"
#include "UldScripts.h"
#include "Vehicle.h"
#include <algorithm>

namespace UldMimiron
{
namespace
{
struct StagedMechs
{
    Creature* mkII;
    Creature* vx001;
    Creature* acu;
};

struct BlockPlace
{
    uint32 row;
    float across;
};

bool Spent(Creature* mech)
{
    return mech && !Selectable(mech) && mech->GetHealthPct() < ULDUAR_MIMIRON_SPENT_HEALTH_PCT;
}

bool MimironRides(Creature* mech, int8 seat)
{
    Vehicle* kit = mech ? mech->GetVehicleKit() : nullptr;
    Unit* pilot = kit ? kit->GetPassenger(seat) : nullptr;
    return pilot && pilot->GetEntry() == NPC_MIMIRON;
}

MimironHandoverStep OpeningStep(MimironHandoverState const& state, StagedMechs const& mechs)
{
    if (!mechs.mkII || mechs.vx001 || mechs.acu || Selectable(mechs.mkII) || Spent(mechs.mkII))
        return MimironHandoverStep::None;

    return state.seedsUp ? MimironHandoverStep::Opening : MimironHandoverStep::Pocket;
}

MimironHandoverStep BandStep(StagedMechs const& mechs)
{
    if (mechs.acu || !Spent(mechs.mkII))
        return MimironHandoverStep::None;

    if (!mechs.vx001)
        return MimironHandoverStep::Hold;

    if (Selectable(mechs.vx001) || mechs.vx001->GetVehicleBase() || Spent(mechs.vx001))
        return MimironHandoverStep::None;

    return MimironRides(mechs.vx001, 0) || MimironRides(mechs.vx001, 1) ? MimironHandoverStep::WalkIn
                                                                       : MimironHandoverStep::Late;
}

float PickHoldBearing(Player* bot)
{
    float const middle = ULDUAR_MIMIRON_HOLD_OUTER_RADIUS -
                         0.5f * ULDUAR_MIMIRON_HOLD_ROW_STEP * static_cast<float>(ULDUAR_MIMIRON_HOLD_ROWS - 1);

    float picked = 0.0f;
    MimironFirePick best;
    for (uint32 i = 0; i < ULDUAR_MIMIRON_HOLD_BEARINGS; ++i)
    {
        float const bearing = 2.0f * RAID_PI * static_cast<float>(i) / static_cast<float>(ULDUAR_MIMIRON_HOLD_BEARINGS);
        Point const centre = Ahead(PointOf(ULDUAR_MIMIRON_ROOM_CENTER), bearing, middle);
        if (best.Better(CountNear(FloorOf(bot).flames, centre, ULDUAR_MIMIRON_HOLD_CLEAR_RADIUS),
                        Distance(centre, PointOf(ULDUAR_MIMIRON_PHASE1_TANK_SPOT))))
            picked = bearing;
    }

    return picked;
}

BlockPlace PlaceInBlock(uint32 index, uint32 count, uint32 rows)
{
    uint32 const perRow = (count + rows - 1) / rows;
    uint32 const row = index / perRow;
    uint32 const inRow = std::min(perRow, count - row * perRow);
    return {row, static_cast<float>(index % perRow) - 0.5f * static_cast<float>(inRow - 1)};
}

uint32 PocketRows(uint32 count)
{
    uint32 rows = 1;
    while (rows * rows < count)
        ++rows;

    return rows;
}

Position PocketPoint(Position const& pocket, float depth, float lateral)
{
    float const inward = Bearing(PointOf(pocket), PointOf(ULDUAR_MIMIRON_ROOM_CENTER));
    return OnFloor(Ahead(Ahead(PointOf(pocket), inward, depth), inward + 0.5f * RAID_PI, lateral));
}

std::optional<MimironSlot> PocketBlockSlot(Player* bot, Position const& pocket)
{
    std::vector<Player*> const members = LivingRaiders(bot);
    if (members.empty())
        return std::nullopt;

    uint32 const count = static_cast<uint32>(members.size());
    uint32 const index = IndexOf(bot, members);
    BlockPlace const place = PlaceInBlock(index, count, PocketRows(count));
    return MimironSlot{PocketPoint(pocket, static_cast<float>(place.row) * ULDUAR_MIMIRON_HOLD_ROW_STEP,
                                   place.across * ULDUAR_MIMIRON_HOLD_SPACING)};
}

Position PickPocket(Player* bot)
{
    std::vector<Player*> const members = LivingRaiders(bot);
    Point raid = members.empty() ? At(bot) : Point();
    for (Player* member : members)
    {
        raid.x += member->GetPositionX() / members.size();
        raid.y += member->GetPositionY() / members.size();
    }

    uint32 const rows = PocketRows(static_cast<uint32>(members.size()));
    float const depth = 0.5f * ULDUAR_MIMIRON_HOLD_ROW_STEP * static_cast<float>(rows - 1);

    Position picked = ULDUAR_MIMIRON_POCKET_NORTH;
    MimironFirePick best;
    for (Position const& pocket : {ULDUAR_MIMIRON_POCKET_NORTH, ULDUAR_MIMIRON_POCKET_SOUTH})
    {
        Point const middle = PointOf(PocketPoint(pocket, depth, 0.0f));
        if (best.Better(CountNear(FloorOf(bot).flames, middle, ULDUAR_MIMIRON_HOLD_CLEAR_RADIUS),
                        Distance(middle, raid)))
            picked = pocket;
    }

    return picked;
}

MimironPocketHandover ReadPocketHandover(MimironPocketHandover latched, StagedMechs const& mechs)
{
    if (Spent(mechs.acu))
        return latched == MimironPocketHandover::ToPhase4 || !mechs.acu->GetVehicleBase()
                   ? MimironPocketHandover::ToPhase4
                   : MimironPocketHandover::None;

    return Spent(mechs.vx001) && !mechs.vx001->GetVehicleBase() ? MimironPocketHandover::ToAerialUnit
                                                                : MimironPocketHandover::None;
}

void ResetPocket(MimironHandoverState& state)
{
    state.pocketHandover = MimironPocketHandover::None;
    state.pocketPicked = false;
    state.pocketWalkIn = false;
}

bool HeldForSeeds(MimironHandoverState const& state)
{
    uint32 const since = state.seedSeenMs ? GetMSTimeDiffToNow(state.seedSeenMs) : 0;
    return state.seedSeenMs && since + ULDUAR_MIMIRON_POCKET_SEED_WAIT_MS >= ULDUAR_MIMIRON_SEED_INTERVAL_MS &&
           since < ULDUAR_MIMIRON_SEED_INTERVAL_MS + ULDUAR_MIMIRON_POCKET_SEED_LATE_MS;
}

MimironHandoverStep PocketStep(MimironHandoverState& state, Player* bot, StagedMechs const& mechs)
{
    MimironPocketHandover const handover = ReadPocketHandover(state.pocketHandover, mechs);
    if (handover != state.pocketHandover)
    {
        ResetPocket(state);
        state.pocketHandover = handover;
    }

    if (handover == MimironPocketHandover::None ||
        !RoomUnits(bot, {NPC_EMERGENCY_FIRE_BOT, NPC_JUNK_BOT, NPC_ASSAULT_BOT, NPC_BOMB_BOT},
                   ULDUAR_MIMIRON_STAGING_SEARCH_RANGE)
             .empty())
        return MimironHandoverStep::None;

    bool const pilotIn = handover == MimironPocketHandover::ToPhase4 ? mechs.vx001 && mechs.vx001->GetVehicleBase()
                                                                     : MimironRides(mechs.acu, 0);
    if (state.pocketWalkIn || pilotIn)
    {
        if (!state.pocketPicked)
            return MimironHandoverStep::None;

        if (!state.pocketWalkIn && HeldForSeeds(state))
            return MimironHandoverStep::Pocket;

        state.pocketWalkIn = true;
        return MimironHandoverStep::WalkIn;
    }

    if (!state.pocketPicked)
    {
        state.pocket = PickPocket(bot);
        state.pocketPicked = true;
    }

    return MimironHandoverStep::Pocket;
}

std::optional<MimironSlot> OpeningPocketSlot(Player* bot)
{
    if (!FirefighterOn(bot) || BossStateGateLive(AiOf(bot), ULD_BOSS_MIMIRON) || !InRoom(bot))
        return std::nullopt;

    Player* master = AiOf(bot)->GetMaster();
    if (master && master != bot && master->IsInMap(bot) && !InRoom(master))
        return std::nullopt;

    return PocketBlockSlot(bot, ULDUAR_MIMIRON_POCKET_NORTH);
}
}

void UpdateSeedClock(MimironHandoverState& state, Player* bot)
{
    state.seedsUp = false;
    if (!FirefighterOn(bot))
    {
        state.seedCounter = 0;
        state.seedSeenMs = 0;
        return;
    }

    for (Creature* seed : RoomUnits(bot, {NPC_FLAMES_INITIAL}, ULDUAR_MIMIRON_STAGING_SEARCH_RANGE))
    {
        state.seedsUp = true;
        if (seed->GetGUID().GetCounter() <= state.seedCounter)
            continue;

        state.seedCounter = seed->GetGUID().GetCounter();
        state.seedSeenMs = getMSTime();
    }
}

void UpdateHandover(MimironHandoverState& state, Player* bot)
{
    state.scanMs = getMSTime();
    if (!FirefighterOn(bot))
    {
        ResetHandover(state);
        return;
    }

    StagedMechs const mechs{StagedUnit(bot, NPC_LEVIATHAN_MKII), StagedUnit(bot, NPC_VX001),
                            StagedUnit(bot, NPC_AERIAL_COMMAND_UNIT)};
    MimironHandoverStep const opening = OpeningStep(state, mechs);
    if (opening != MimironHandoverStep::None)
    {
        state.step = opening;
        state.picked = false;
        ResetPocket(state);
        state.pocketPicked = true;
        state.pocket = ULDUAR_MIMIRON_POCKET_NORTH;
        return;
    }

    MimironHandoverStep const band = BandStep(mechs);
    if (band == MimironHandoverStep::None)
    {
        state.picked = false;
        state.step = PocketStep(state, bot, mechs);
        return;
    }

    state.step = band;
    ResetPocket(state);
    if (!state.picked)
    {
        state.bearing = PickHoldBearing(bot);
        state.picked = true;
    }
}

void ResetHandover(MimironHandoverState& state)
{
    state.step = MimironHandoverStep::None;
    state.picked = false;
    ResetPocket(state);
}

MimironHandoverStep HandoverStepOf(Player* bot)
{
    MimironState const* state =
        ViewOf(bot).nearRoom && !ViewOf(bot).Focus() ? MimironStateOf(bot) : nullptr;
    if (!state || !state->handover.scanMs ||
        GetMSTimeDiffToNow(state->handover.scanMs) > ULDUAR_MIMIRON_HANDOVER_STALE_MS)
        return MimironHandoverStep::None;

    return state->handover.step;
}

std::optional<MimironSlot> HoldSlot(Player* bot)
{
    MimironState const* state = MimironStateOf(bot);
    std::vector<Player*> const members = LivingRaiders(bot);
    if (!state || !state->handover.picked || members.empty())
        return std::nullopt;

    uint32 const count = static_cast<uint32>(members.size());
    uint32 const index = IndexOf(bot, members);
    BlockPlace const place = PlaceInBlock(index, count, ULDUAR_MIMIRON_HOLD_ROWS);
    float const radius =
        ULDUAR_MIMIRON_HOLD_OUTER_RADIUS - static_cast<float>(place.row) * ULDUAR_MIMIRON_HOLD_ROW_STEP;
    float const bearing = state->handover.bearing + place.across * ULDUAR_MIMIRON_HOLD_SPACING / radius;
    return MimironSlot{Out(ULDUAR_MIMIRON_ROOM_CENTER, bearing, radius)};
}

std::optional<MimironSlot> PocketSlot(Player* bot)
{
    MimironState const* state = MimironStateOf(bot);
    return state && state->handover.pocketPicked ? PocketBlockSlot(bot, state->handover.pocket) : std::nullopt;
}

bool OpeningPocketHeld(Player* bot) { return OpeningPocketSlot(bot).has_value(); }

bool OpeningPocketDue(Player* bot)
{
    std::optional<MimironSlot> const slot = OpeningPocketSlot(bot);
    return slot && bot->GetExactDist2d(slot->at) > slot->tolerance;
}

bool WalkToOpeningPocket(RaidWalkAction& walk, Player* bot)
{
    std::optional<MimironSlot> const slot = OpeningPocketSlot(bot);
    return slot && bot->GetExactDist2d(slot->at) > slot->tolerance &&
           walk.MoveTo(bot->GetMapId(), slot->at.GetPositionX(), slot->at.GetPositionY(), slot->at.GetPositionZ(),
                       false, false, false, true, MovementPriority::MOVEMENT_NORMAL);
}

bool HandoverDrinkHeld(Player* bot)
{
    MimironHandoverStep const step = HandoverStepOf(bot);
    if (step == MimironHandoverStep::Late || step == MimironHandoverStep::WalkIn ||
        step == MimironHandoverStep::Pocket)
        return true;

    if (step != MimironHandoverStep::Hold)
        return false;

    std::optional<MimironSlot> const& slot = SlotOf(bot);
    return slot && bot->GetExactDist2d(slot->at) > ULDUAR_MIMIRON_SPREAD_TOLERANCE;
}

bool HandoverFollowHeld(Player* bot) { return HandoverStepOf(bot) != MimironHandoverStep::None && SlotOf(bot); }
}
