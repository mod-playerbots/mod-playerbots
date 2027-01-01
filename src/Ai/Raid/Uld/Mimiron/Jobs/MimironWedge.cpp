/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironWedge.h"
#include "Map.h"
#include "MimironHazards.h"
#include "Playerbots.h"
#include "RaidInstanceState.h"
#include <algorithm>
#include <cmath>

namespace UldMimiron
{
namespace
{
struct WedgeShape
{
    float firstRow;
    uint32 maxRows;
    float halfAngle;
    float spacing;
};

constexpr WedgeShape CAMP{ULDUAR_MIMIRON_PHASE1_CAMP_FIRST_ROW, ULDUAR_MIMIRON_PHASE1_CAMP_ROWS,
                          ULDUAR_MIMIRON_PHASE1_CAMP_HALF_ANGLE, ULDUAR_MIMIRON_PHASE1_CAMP_SPACING};

struct Lineup
{
    uint32 tick = 0;
    std::vector<Player*> wedge;
    std::vector<Player*> melee;
    std::vector<Player*> phase4Melee;
};

RaidInstanceState<Lineup> lineups;

Lineup const& LineupOf(Player* bot)
{
    Lineup& lineup = lineups.For(bot->GetInstanceId());
    if (lineup.tick == WorldTick())
        return lineup;

    lineup = Lineup();
    lineup.tick = WorldTick();
    for (Player* member : Raiders(bot))
    {
        if (!member->IsAlive())
            continue;

        bool const ranged = PlayerbotAI::IsRanged(member);
        bool const mainTank = PlayerbotAI::IsMainTank(member);
        if (!ranged)
            lineup.melee.push_back(member);

        if (!mainTank)
            (ranged ? lineup.wedge : lineup.phase4Melee).push_back(member);
    }
    return lineup;
}

WedgeShape RangedShape()
{
    float const depth = std::max(sPlayerbotAIConfig.SpellDistance - ULDUAR_MIMIRON_SPREAD_RANGE_MARGIN -
                                     ULDUAR_MIMIRON_PHASE3_MIN_RADIUS,
                                 0.0f);
    return {ULDUAR_MIMIRON_PHASE3_MIN_RADIUS, 1u + static_cast<uint32>(depth / ULDUAR_MIMIRON_PHASE3_SPACING),
            ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE, ULDUAR_MIMIRON_PHASE3_SPACING};
}

uint32 WedgeRows(WedgeShape const& shape, uint32 count)
{
    uint32 held = 0;
    for (uint32 rows = 1; rows <= shape.maxRows; ++rows)
    {
        float const radius = shape.firstRow + (rows - 1) * shape.spacing;
        held += static_cast<uint32>(2.0f * shape.halfAngle * radius / shape.spacing);
        if (held >= count)
            return rows;
    }

    return shape.maxRows;
}

std::vector<Position> WedgeStands(WedgeShape const& shape, Position const& anchor, float centreline, uint32 count)
{
    uint32 const rows = WedgeRows(shape, count);
    std::vector<Position> stands;
    stands.reserve(count);
    for (uint32 row = 0; row < rows; ++row)
    {
        uint32 const size = count / rows + (row < count % rows ? 1 : 0);
        for (uint32 i = 0; i < size; ++i)
        {
            float const offset =
                size == 1 ? 0.0f : -shape.halfAngle + 2.0f * shape.halfAngle * static_cast<float>(i) / (size - 1);
            stands.push_back(Out(anchor, centreline + offset, shape.firstRow + row * shape.spacing));
        }
    }

    return stands;
}

float FocusReach(Unit* focus)
{
    return std::max(sPlayerbotAIConfig.SpellDistance + focus->GetCombatReach() + DEFAULT_COMBAT_REACH -
                        ULDUAR_MIMIRON_SPREAD_RANGE_MARGIN,
                    1.0f);
}

float ReachExcess(Position const& slot, Unit* focus, float reach, Point shift)
{
    float const dz = focus->GetPositionZ() - slot.GetPositionZ();
    return focus->GetExactDist2d(slot.GetPositionX() + shift.x, slot.GetPositionY() + shift.y) -
           std::sqrt(std::max(reach * reach - dz * dz, 0.0f));
}

Point ShiftIntoRange(std::vector<Position> const& slots, Unit* focus, float inset)
{
    Point shift;
    float const reach = std::max(FocusReach(focus) - inset, 1.0f);
    for (uint32 pass = 0; pass < 3; ++pass)
    {
        float worst = 0.0f;
        Point from;
        for (Position const& slot : slots)
        {
            float const excess = ReachExcess(slot, focus, reach, shift);
            if (excess <= worst)
                continue;

            worst = excess;
            from = {slot.GetPositionX() + shift.x, slot.GetPositionY() + shift.y};
        }

        if (worst <= 0.0f)
            break;

        shift = Ahead(shift, Bearing(from, At(focus)), worst);
    }

    return shift;
}

std::vector<Position> CampSlots(Position const& anchor, Unit* focus, uint32 count, float turn)
{
    Position const& hub = ULDUAR_MIMIRON_PHASE1_TANK_SPOT;
    float const centreline = Bearing(PointOf(hub), PointOf(anchor));
    float const toRoom = Turn(Bearing(PointOf(hub), PointOf(ULDUAR_MIMIRON_ROOM_CENTER)) - centreline);
    std::vector<Position> slots =
        WedgeStands(CAMP, hub, centreline + std::copysign(std::min(turn, std::fabs(toRoom)), toRoom), count);
    if (!focus)
        return slots;

    Point const shift = ShiftIntoRange(slots, focus, 0.0f);
    for (Position& slot : slots)
        slot.Relocate(slot.GetPositionX() + shift.x, slot.GetPositionY() + shift.y, slot.GetPositionZ());

    return slots;
}

bool SeesFocus(Position const& slot, Unit* focus)
{
    Position const eye(slot.GetPositionX(), slot.GetPositionY(),
                       slot.GetPositionZ() + ULDUAR_MIMIRON_CAMP_SIGHT_EYE);
    Position const hit = focus->GetHitSpherePointFor(eye);
    return focus->GetMap()->isInLineOfSight(eye.GetPositionX(), eye.GetPositionY(), eye.GetPositionZ(),
                                            hit.GetPositionX(), hit.GetPositionY(), hit.GetPositionZ(),
                                            focus->GetPhaseMask(), LINEOFSIGHT_ALL_CHECKS,
                                            VMAP::ModelIgnoreFlags::Nothing);
}

void UpdateStackAnchor(MimironFightState& state, Player* bot)
{
    if (!ScanDue(state.stackScanMs, ULDUAR_MIMIRON_SCAN_INTERVAL_MS))
        return;

    state.stackScanMs = getMSTime();
    if (!ScanDue(state.stackPickedMs, ULDUAR_MIMIRON_STACK_HOLD_MS))
        return;

    auto const fire = [&](uint32 spot)
    {
        return CountNear(FloorOf(bot).flames, PointOf(ULDUAR_MIMIRON_PHASE1_STACK_SPOTS[spot]),
                         ULDUAR_MIMIRON_STACK_FIRE_RADIUS);
    };
    uint32 const live = state.stackAnchor;
    uint32 const other = 1 - live;
    uint32 const liveFire = fire(live);
    if (liveFire <= ULDUAR_MIMIRON_STACK_FIRE_LIMIT || fire(other) + ULDUAR_MIMIRON_STACK_FIRE_MARGIN > liveFire)
        return;

    state.stackAnchor = other;
    state.stackPickedMs = getMSTime();
}

void UpdateCampTurn(MimironFightState& state, Player* bot, uint32 count)
{
    if (!ScanDue(state.campTurnScanMs, ULDUAR_MIMIRON_SCAN_INTERVAL_MS))
        return;

    state.campTurnScanMs = getMSTime();
    Unit* const focus = ViewOf(bot).mkII;
    float const before = state.campTurn;
    for (float turn = 0.0f; turn <= ULDUAR_MIMIRON_CAMP_SIGHT_MAX + 0.001f; turn += ULDUAR_MIMIRON_CAMP_SIGHT_STEP)
    {
        if (!std::ranges::all_of(CampSlots(ULDUAR_MIMIRON_PHASE1_STACK_SPOTS[state.stackAnchor], focus, count, turn),
                                 [focus](Position const& slot) { return SeesFocus(slot, focus); }))
            continue;

        if (turn > before)
            state.campTurnRaisedMs = getMSTime();

        if (turn > before || GetMSTimeDiffToNow(state.campTurnRaisedMs) >= ULDUAR_MIMIRON_CAMP_SIGHT_HOLD_MS)
            state.campTurn = turn;

        break;
    }
}

uint32 WedgeFire(MimironFloor const& floor, Point anchor, float centreline, float outerRow)
{
    return static_cast<uint32>(std::ranges::count_if(
        floor.flames,
        [&](Point flame)
        {
            float const gap = Distance(anchor, flame);
            if (gap < ULDUAR_MIMIRON_PHASE3_MIN_RADIUS - ULDUAR_MIMIRON_FLAMES_RADIUS ||
                gap > outerRow + ULDUAR_MIMIRON_FLAMES_RADIUS)
                return false;

            float const grow =
                std::asin(ULDUAR_MIMIRON_FLAMES_RADIUS / std::max(gap, ULDUAR_MIMIRON_FLAMES_RADIUS));
            return std::fabs(Turn(Bearing(anchor, flame) - centreline)) <=
                   ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE + grow;
        }));
}

void SettleWedgeOffFire(MimironFightState& state, Player* bot)
{
    if (!state.wedgeAimedMs || state.wedgeSettledAimMs == state.wedgeAimedMs ||
        static_cast<float>(GetMSTimeDiffToNow(state.wedgeAimedMs)) <
            ULDUAR_MIMIRON_BARRAGE_FIRE_SECONDS * IN_MILLISECONDS)
        return;

    state.wedgeSettledAimMs = state.wedgeAimedMs;
    MimironView const& view = ViewOf(bot);
    uint32 const count = view.Phase2() ? static_cast<uint32>(WedgeMembers(bot).size()) : 0;
    if (count == 0)
        return;

    WedgeShape const shape = RangedShape();
    float const outerRow = shape.firstRow + static_cast<float>(WedgeRows(shape, count) - 1) * shape.spacing;
    Point const anchor = ClampToRoom(At(view.vx001));
    MimironFloor const& floor = FloorOf(bot);

    float const current = state.wedgeBearing;
    uint32 const liveFire = WedgeFire(floor, anchor, current, outerRow);
    float picked = current;
    MimironFirePick best{liveFire};
    for (uint32 i = 0; i < ULDUAR_MIMIRON_WEDGE_FIRE_BEARINGS; ++i)
    {
        float const bearing =
            2.0f * RAID_PI * static_cast<float>(i) / static_cast<float>(ULDUAR_MIMIRON_WEDGE_FIRE_BEARINGS);
        float const turn = std::fabs(Turn(bearing - current));
        if (turn > ULDUAR_MIMIRON_WEDGE_MAX_TURN)
            continue;

        if (best.Better(WedgeFire(floor, anchor, bearing, outerRow), turn))
            picked = bearing;
    }

    if (liveFire > ULDUAR_MIMIRON_WEDGE_FIRE_LIMIT && best.fire + ULDUAR_MIMIRON_WEDGE_FIRE_MARGIN <= liveFire)
        state.wedgeBearing = picked;
}
}

uint32 IndexOf(Player* bot, std::vector<Player*> const& members)
{
    auto const found = std::ranges::find(members, bot);
    return found != members.end() ? static_cast<uint32>(found - members.begin()) : 0;
}

bool IsWedgeMember(Player* member)
{
    return member->IsAlive() && PlayerbotAI::IsRanged(member) && !PlayerbotAI::IsMainTank(member);
}

std::vector<Player*> const& WedgeMembers(Player* bot) { return LineupOf(bot).wedge; }

std::vector<Position> RangedWedge(Position const& anchor, float centreline, uint32 count)
{
    return WedgeStands(RangedShape(), anchor, centreline, count);
}

uint32 FirefighterWedgeIndex(Player* bot, std::vector<Player*> const& members)
{
    uint32 const count = static_cast<uint32>(members.size());
    uint32 const rows = WedgeRows(RangedShape(), count);
    uint32 const frontRow = count / rows + (count % rows ? 1 : 0);
    uint32 const healers = std::min(
        static_cast<uint32>(std::ranges::count_if(members, [](Player* member) { return PlayerbotAI::IsHeal(member); })),
        frontRow);
    auto const healerSeat = [&](uint32 healer) { return (2 * healer + 1) * frontRow / (2 * healers); };

    std::vector<bool> reserved(count, false);
    for (uint32 healer = 0; healer < healers; ++healer)
        reserved[healerSeat(healer)] = true;

    uint32 healer = 0;
    uint32 next = 0;
    for (Player* member : members)
    {
        uint32 index = 0;
        if (PlayerbotAI::IsHeal(member) && healer < healers)
            index = healerSeat(healer++);
        else
        {
            while (next < count && reserved[next])
                ++next;

            index = std::min(next++, count - 1);
        }

        if (member == bot)
            return index;
    }

    return 0;
}

Point ClampToRoom(Point anchor)
{
    Point const centre = PointOf(ULDUAR_MIMIRON_ROOM_CENTER);
    return Within(centre, anchor, ULDUAR_MIMIRON_ROOM_RADIUS)
               ? anchor
               : Ahead(centre, Bearing(centre, anchor), ULDUAR_MIMIRON_ROOM_RADIUS);
}

float East() { return Bearing(PointOf(ULDUAR_MIMIRON_ROOM_CENTER), PointOf(ULDUAR_MIMIRON_PHASE3_STAGE)); }

float WedgeCentreline(Player* bot)
{
    MimironState const* state = MimironStateOf(bot);
    return state && state->fight.wedgeAimedMs ? state->fight.wedgeBearing : East();
}

void UpdateWedgeAim(MimironFightState& state, Player* bot)
{
    std::optional<MimironBarrageWindow> const& window = BarrageOf(bot);
    if (!window)
    {
        SettleWedgeOffFire(state, bot);
        return;
    }

    if (window->untilLive <= 0.0f || !ScanDue(state.wedgeAimedMs, ULDUAR_MIMIRON_WEDGE_REAIM_MS))
        return;

    float const current = state.wedgeAimedMs ? state.wedgeBearing : East();
    auto const clear = [&](float edge)
    {
        return BarrageSafe(ViewOf(bot).vx001, window,
                           Ahead(PointOf(ULDUAR_MIMIRON_ROOM_CENTER), current + edge, ULDUAR_MIMIRON_SPREAD_RADIUS),
                           0.0f);
    };
    if (clear(-ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE) && clear(0.0f) && clear(ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE))
        return;

    state.wedgeBearing = Position::NormalizeOrientation(window->lead + RAID_PI - 0.5f * window->sweep);
    state.wedgeAimedMs = getMSTime();
}

Position CampSlot(Player* bot, Unit* focus, uint32 index, uint32 count)
{
    MimironState const* state = MimironStateOf(bot);
    return CampSlots(ULDUAR_MIMIRON_PHASE1_STACK_SPOTS[state ? state->fight.stackAnchor : 0], focus, count,
                     state ? state->fight.campTurn : 0.0f)[index];
}

void UpdateCamp(MimironFightState& state, Player* bot)
{
    uint32 const count = static_cast<uint32>(WedgeMembers(bot).size());
    if (!count)
        return;

    UpdateStackAnchor(state, bot);
    UpdateCampTurn(state, bot, count);
}

Point StickyShift(Player* bot, std::vector<Position> const& slots, Unit* focus)
{
    MimironState const* state = MimironStateOf(bot);
    return state && state->fight.shiftFocusEntry == focus->GetEntry()
               ? state->fight.shift
               : ShiftIntoRange(slots, focus, ULDUAR_MIMIRON_SHIFT_SLACK);
}

void UpdateStickyShift(MimironFightState& state, std::vector<Position> const& slots, Unit* focus)
{
    Point const shift = ShiftIntoRange(slots, focus, ULDUAR_MIMIRON_SHIFT_SLACK);
    float const reach = FocusReach(focus);
    if (state.shiftFocusEntry == focus->GetEntry() &&
        std::ranges::all_of(slots, [&](Position const& slot)
                            { return ReachExcess(slot, focus, reach, state.shift) <= 0.0f; }) &&
        Distance(state.shift, shift) <= ULDUAR_MIMIRON_SHIFT_SLACK)
        return;

    state.shiftFocusEntry = focus->GetEntry();
    state.shift = shift;
}

std::vector<Player*> const& MeleeArc(Player* bot, bool phase4)
{
    return phase4 ? LineupOf(bot).phase4Melee : LineupOf(bot).melee;
}

float ClumpOffset(uint32 index, uint32 count)
{
    return index < (count + 1) / 2 ? -ULDUAR_MIMIRON_PHASE2_MELEE_HALF_ANGLE : ULDUAR_MIMIRON_PHASE2_MELEE_HALF_ANGLE;
}

std::optional<MimironSector> OtherGroupSector(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    if (!view.firefighter || !view.Phase2())
        return std::nullopt;

    if (view.ranged)
        return MimironSector{WedgeCentreline(bot) + RAID_PI, ULDUAR_MIMIRON_PHASE2_MELEE_HALF_ANGLE +
                                                                 ULDUAR_MIMIRON_PHASE2_CLUMP_HALF_ANGLE +
                                                                 ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE};

    return MimironSector{WedgeCentreline(bot),
                         ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE + ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE};
}

std::optional<MimironSector> OtherClumpSector(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    if (view.ranged || !view.firefighter || !view.Phase2())
        return std::nullopt;

    std::vector<Player*> const& arc = MeleeArc(bot, false);
    if (!std::ranges::count(arc, bot) || arc.size() < 2)
        return std::nullopt;

    return MimironSector{WedgeCentreline(bot) + RAID_PI - ClumpOffset(IndexOf(bot, arc), arc.size()),
                         ULDUAR_MIMIRON_PHASE2_CLUMP_HALF_ANGLE + ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE};
}

std::optional<MimironSector> ClumpBandSector(Player* bot)
{
    std::optional<MimironSector> const other = OtherClumpSector(bot);
    if (!other)
        return std::nullopt;

    float const back = WedgeCentreline(bot) + RAID_PI;
    float const flank =
        RAID_PI - ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE - ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE;
    float const inner = ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE;
    return MimironSector{back + std::copysign((flank - inner) / 2.0f, Turn(other->centre - back)),
                         (flank + inner) / 2.0f};
}

std::optional<float> Phase2BombLean(Player* bot, Point frostBomb)
{
    if (!OtherClumpSector(bot))
        return std::nullopt;

    std::vector<Player*> healers = LivingRaiders(bot);
    std::erase_if(healers, [bot](Player* member) { return member == bot || !PlayerbotAI::IsHeal(member); });
    if (healers.empty())
        return std::nullopt;

    Point middle;
    for (Player* healer : healers)
    {
        middle.x += healer->GetPositionX() / healers.size();
        middle.y += healer->GetPositionY() / healers.size();
    }

    float const away = Bearing(frostBomb, At(bot));
    float const off = Turn(Bearing(frostBomb, middle) - away);
    return away + std::round(off / ULDUAR_MIMIRON_FLEE_FAN_STEP) * ULDUAR_MIMIRON_FLEE_FAN_STEP;
}
}
