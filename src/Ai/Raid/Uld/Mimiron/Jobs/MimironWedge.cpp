/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironWedge.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "EncounterHelpers.h"
#include "Group.h"
#include "Map.h"
#include "MimironHazards.h"
#include "MimironState.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Timer.h"
#include "UldHardMode.h"
#include "UldTargets.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
namespace
{
uint32 MimironWedgeRows(float firstRow, uint32 maxRows, uint32 count, float halfAngle, float spacing)
{
    uint32 held = 0;
    for (uint32 rows = 1; rows <= maxRows; ++rows)
    {
        float const radius = firstRow + (rows - 1) * spacing;
        held += static_cast<uint32>(2.0f * halfAngle * radius / spacing);
        if (held >= count)
            return rows;
    }

    return maxRows;
}

uint32 CountMimironWedgeMembers(Group* group)
{
    uint32 count = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (IsMimironWedgeMember(ref->GetSource()))
            ++count;

    return count;
}

uint32 MimironWedgeFire(MimironFirefighterHazards const& hazards, Position const& anchor, float centreline,
                        float outerRow)
{
    uint32 fire = 0;
    for (Position const& flame : hazards.flames)
    {
        float const dist = anchor.GetExactDist2d(flame.GetPositionX(), flame.GetPositionY());
        if (dist < ULDUAR_MIMIRON_PHASE3_MIN_RADIUS - ULDUAR_MIMIRON_FLAMES_RADIUS ||
            dist > outerRow + ULDUAR_MIMIRON_FLAMES_RADIUS)
            continue;

        float off = Position::NormalizeOrientation(anchor.GetAngle(flame.GetPositionX(), flame.GetPositionY()) -
                                                   centreline);
        if (off > static_cast<float>(M_PI))
            off -= 2.0f * static_cast<float>(M_PI);

        float const grow =
            std::asin(std::min(1.0f, ULDUAR_MIMIRON_FLAMES_RADIUS / std::max(dist, ULDUAR_MIMIRON_FLAMES_RADIUS)));
        if (std::fabs(off) <= ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE + grow)
            ++fire;
    }

    return fire;
}

float MimironWedgeReach(Unit* focus)
{
    return std::max(sPlayerbotAIConfig.SpellDistance + focus->GetCombatReach() + DEFAULT_COMBAT_REACH -
                        ULDUAR_MIMIRON_SPREAD_RANGE_MARGIN,
                    1.0f);
}

float MimironSlotExcess(Position const& slot, Unit* focus, float reach, float shiftX, float shiftY)
{
    float const dz = focus->GetPositionZ() - slot.GetPositionZ();
    float const floor = std::sqrt(std::max(reach * reach - dz * dz, 0.0f));
    return focus->GetExactDist2d(slot.GetPositionX() + shiftX, slot.GetPositionY() + shiftY) - floor;
}

void MimironShiftIntoRange(std::vector<Position> const& slots, Unit* focus, float& shiftX, float& shiftY,
                           float inset = 0.0f)
{
    shiftX = 0.0f;
    shiftY = 0.0f;
    if (!focus)
        return;

    float const reach = std::max(MimironWedgeReach(focus) - inset, 1.0f);

    for (uint32 pass = 0; pass < 3; ++pass)
    {
        float worst = 0.0f;
        float worstX = 0.0f;
        float worstY = 0.0f;
        for (Position const& slot : slots)
        {
            float const excess = MimironSlotExcess(slot, focus, reach, shiftX, shiftY);
            if (excess > worst)
            {
                worst = excess;
                worstX = slot.GetPositionX() + shiftX;
                worstY = slot.GetPositionY() + shiftY;
            }
        }

        if (worst <= 0.0f)
            break;

        float const bearing = std::atan2(focus->GetPositionY() - worstY, focus->GetPositionX() - worstX);
        shiftX += worst * std::cos(bearing);
        shiftY += worst * std::sin(bearing);
    }
}

std::vector<Position> MimironPhase1CampSlots(Position const& anchor, Unit* focus, uint32 count, float turn)
{
    Position const& hub = ULDUAR_MIMIRON_PHASE1_TANK_SPOT;
    float centreline = hub.GetAngle(anchor.GetPositionX(), anchor.GetPositionY());

    float toRoom = Position::NormalizeOrientation(
        hub.GetAngle(ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX(), ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY()) -
        centreline);
    if (toRoom > static_cast<float>(M_PI))
        toRoom -= 2.0f * static_cast<float>(M_PI);
    centreline += (toRoom >= 0.0f ? 1.0f : -1.0f) * std::min(turn, std::fabs(toRoom));

    uint32 const rows =
        MimironWedgeRows(ULDUAR_MIMIRON_PHASE1_CAMP_FIRST_ROW, ULDUAR_MIMIRON_PHASE1_CAMP_ROWS, count,
                         ULDUAR_MIMIRON_PHASE1_CAMP_HALF_ANGLE, ULDUAR_MIMIRON_PHASE1_CAMP_SPACING);

    std::vector<Position> slots;
    slots.reserve(count);
    for (uint32 i = 0; i < count; ++i)
    {
        float radius = 0.0f;
        float offset = 0.0f;
        MimironWedgeSlot(ULDUAR_MIMIRON_PHASE1_CAMP_FIRST_ROW, rows, i, count,
                         ULDUAR_MIMIRON_PHASE1_CAMP_HALF_ANGLE, ULDUAR_MIMIRON_PHASE1_CAMP_SPACING,
                         radius, offset);

        float const bearing = Position::NormalizeOrientation(centreline + offset);
        slots.emplace_back(hub.GetPositionX() + radius * std::cos(bearing),
                           hub.GetPositionY() + radius * std::sin(bearing), hub.GetPositionZ());
    }

    float shiftX = 0.0f;
    float shiftY = 0.0f;
    MimironShiftIntoRange(slots, focus, shiftX, shiftY);

    for (Position& slot : slots)
        slot.Relocate(slot.GetPositionX() + shiftX, slot.GetPositionY() + shiftY, slot.GetPositionZ());

    return slots;
}

bool MimironSlotSeesFocus(Position const& slot, Unit* focus)
{
    Position const eye(slot.GetPositionX(), slot.GetPositionY(),
                       slot.GetPositionZ() + ULDUAR_MIMIRON_CAMP_SIGHT_EYE);
    Position const hit = focus->GetHitSpherePointFor(eye);
    return focus->GetMap()->isInLineOfSight(eye.GetPositionX(), eye.GetPositionY(), eye.GetPositionZ(),
                                            hit.GetPositionX(), hit.GetPositionY(), hit.GetPositionZ(),
                                            focus->GetPhaseMask(), LINEOFSIGHT_ALL_CHECKS,
                                            VMAP::ModelIgnoreFlags::Nothing);
}

void UpdateMimironCampTurn(MimironFightState& state, Position const& anchor, Unit* focus, uint32 count)
{
    if (!focus || (state.campTurnScanMs &&
                   GetMSTimeDiffToNow(state.campTurnScanMs) < ULDUAR_MIMIRON_OBS_SCAN_INTERVAL_MS))
        return;

    state.campTurnScanMs = getMSTime();

    float wanted = -1.0f;
    for (float turn = 0.0f; turn <= ULDUAR_MIMIRON_CAMP_SIGHT_MAX + 0.001f;
         turn += ULDUAR_MIMIRON_CAMP_SIGHT_STEP)
    {
        std::vector<Position> const slots = MimironPhase1CampSlots(anchor, focus, count, turn);
        if (std::all_of(slots.begin(), slots.end(),
                        [focus](Position const& slot) { return MimironSlotSeesFocus(slot, focus); }))
        {
            wanted = turn;
            break;
        }
    }

    if (wanted < 0.0f)
        return;

    if (wanted > state.campTurn)
    {
        state.campTurn = wanted;
        state.campTurnRaisedMs = getMSTime();
    }
    else if (wanted < state.campTurn &&
             GetMSTimeDiffToNow(state.campTurnRaisedMs) >= ULDUAR_MIMIRON_CAMP_SIGHT_HOLD_MS)
        state.campTurn = wanted;
}

void SettleMimironWedgeOffFire(PlayerbotAI* botAI, Player* bot, Unit* vx001, MimironFightState& state,
                               float current)
{
    if (!state.wedgeAimedMs || state.wedgeSettledAimMs == state.wedgeAimedMs ||
        static_cast<float>(GetMSTimeDiffToNow(state.wedgeAimedMs)) <
            ULDUAR_MIMIRON_BARRAGE_FIRE_SECONDS * IN_MILLISECONDS)
        return;

    state.wedgeSettledAimMs = state.wedgeAimedMs;
    if (!IsMimironPhase2(botAI))
        return;

    Group* group = bot->GetGroup();
    uint32 const count = group ? CountMimironWedgeMembers(group) : 0;
    if (count == 0)
        return;

    float const outerRow = ULDUAR_MIMIRON_PHASE3_MIN_RADIUS +
                           static_cast<float>(MimironRangedWedgeRows(count) - 1) * ULDUAR_MIMIRON_PHASE3_SPACING;
    Position const anchor = ClampMimironAnchorToRoom(
        Position(vx001->GetPositionX(), vx001->GetPositionY(), ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ()));
    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);

    uint32 const liveFire = MimironWedgeFire(hazards, anchor, current, outerRow);
    float best = current;
    uint32 bestFire = liveFire;
    float bestTurn = 0.0f;
    for (uint32 i = 0; i < ULDUAR_MIMIRON_WEDGE_FIRE_BEARINGS; ++i)
    {
        float const bearing = 2.0f * static_cast<float>(M_PI) * static_cast<float>(i) /
                              static_cast<float>(ULDUAR_MIMIRON_WEDGE_FIRE_BEARINGS);

        float turn = Position::NormalizeOrientation(bearing - current);
        if (turn > static_cast<float>(M_PI))
            turn = 2.0f * static_cast<float>(M_PI) - turn;

        if (turn > ULDUAR_MIMIRON_WEDGE_MAX_TURN)
            continue;

        uint32 const fire = MimironWedgeFire(hazards, anchor, bearing, outerRow);
        if (fire < bestFire || (fire == bestFire && turn < bestTurn))
        {
            best = bearing;
            bestFire = fire;
            bestTurn = turn;
        }
    }

    bool const move =
        liveFire > ULDUAR_MIMIRON_WEDGE_FIRE_LIMIT && bestFire + ULDUAR_MIMIRON_WEDGE_FIRE_MARGIN <= liveFire;
    if (move)
        state.wedgeBearing = best;
}

void UpdateMimironStackAnchor(MimironFightState& state, PlayerbotAI* botAI)
{
    if (state.stackScanMs &&
        GetMSTimeDiffToNow(state.stackScanMs) < ULDUAR_MIMIRON_OBS_SCAN_INTERVAL_MS)
        return;

    state.stackScanMs = getMSTime();

    if (state.stackPickedMs && GetMSTimeDiffToNow(state.stackPickedMs) < ULDUAR_MIMIRON_STACK_HOLD_MS)
        return;

    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);

    uint32 counts[ULDUAR_MIMIRON_PHASE1_STACK_COUNT] = {};
    for (uint8 i = 0; i < ULDUAR_MIMIRON_PHASE1_STACK_COUNT; ++i)
    {
        Position const& spot = ULDUAR_MIMIRON_PHASE1_STACK_SPOTS[i];
        for (Position const& flame : hazards.flames)
        {
            if (spot.GetExactDist2d(flame.GetPositionX(), flame.GetPositionY()) <=
                ULDUAR_MIMIRON_STACK_FIRE_RADIUS)
                ++counts[i];
        }
    }

    uint8 const live = state.stackAnchor;
    if (counts[live] <= ULDUAR_MIMIRON_STACK_FIRE_LIMIT)
        return;

    uint8 best = live;
    for (uint8 i = 0; i < ULDUAR_MIMIRON_PHASE1_STACK_COUNT; ++i)
        if (counts[i] + ULDUAR_MIMIRON_STACK_FIRE_MARGIN <= counts[best])
            best = i;

    if (best == live)
        return;

    state.stackAnchor = best;
    state.stackPickedMs = getMSTime();
}
}

Position ClampMimironAnchorToRoom(Position anchor)
{
    float const z = ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ();

    float const fromCentre =
        ULDUAR_MIMIRON_ROOM_CENTER.GetExactDist2d(anchor.GetPositionX(), anchor.GetPositionY());
    if (fromCentre > ULDUAR_MIMIRON_ROOM_RADIUS)
    {
        float const bearing =
            ULDUAR_MIMIRON_ROOM_CENTER.GetAngle(anchor.GetPositionX(), anchor.GetPositionY());
        anchor = Position(
            ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX() + ULDUAR_MIMIRON_ROOM_RADIUS * cos(bearing),
            ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY() + ULDUAR_MIMIRON_ROOM_RADIUS * sin(bearing), z);
    }

    return anchor;
}

void MimironWedgeSlot(float firstRow, uint32 rows, uint32 index, uint32 count, float halfAngle,
                      float spacing, float& outRadius, float& outOffset)
{
    uint32 const base = count / rows;
    uint32 const extra = count % rows;

    uint32 row = 0;
    uint32 filled = 0;
    for (; row + 1 < rows; ++row)
    {
        uint32 const size = base + (row < extra ? 1 : 0);
        if (index < filled + size)
            break;

        filled += size;
    }

    uint32 const size = base + (row < extra ? 1 : 0);
    uint32 const slot = index - filled;

    outRadius = firstRow + row * spacing;
    outOffset = size <= 1 ? 0.0f : -halfAngle + 2.0f * halfAngle * slot / (size - 1);
}

uint32 MimironRangedWedgeRows(uint32 count)
{
    float const rangedDepth = std::max(sPlayerbotAIConfig.SpellDistance - ULDUAR_MIMIRON_SPREAD_RANGE_MARGIN -
                                           ULDUAR_MIMIRON_PHASE3_MIN_RADIUS,
                                       0.0f);
    return MimironWedgeRows(ULDUAR_MIMIRON_PHASE3_MIN_RADIUS,
                            1u + static_cast<uint32>(rangedDepth / ULDUAR_MIMIRON_PHASE3_SPACING), count,
                            ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE, ULDUAR_MIMIRON_PHASE3_SPACING);
}

bool IsMimironWedgeMember(Player* member)
{
    return member && member->IsAlive() && PlayerbotAI::IsRanged(member) && !PlayerbotAI::IsMainTank(member);
}

uint32 MimironHardModeWedgeIndex(Group* group, Player* bot, uint32 rows, uint32 count)
{
    uint32 healers = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (IsMimironWedgeMember(ref->GetSource()) && PlayerbotAI::IsHeal(ref->GetSource()))
            ++healers;

    uint32 const frontRow = count / rows + (count % rows ? 1 : 0);
    uint32 const spread = std::min(healers, frontRow);

    std::vector<bool> reserved(count, false);
    for (uint32 k = 0; k < spread; ++k)
        reserved[(2 * k + 1) * frontRow / (2 * spread)] = true;

    uint32 healer = 0;
    uint32 next = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!IsMimironWedgeMember(member))
            continue;

        uint32 index = 0;
        if (PlayerbotAI::IsHeal(member) && healer < spread)
        {
            index = (2 * healer + 1) * frontRow / (2 * spread);
            ++healer;
        }
        else
        {
            while (next < count && reserved[next])
                ++next;

            index = std::min(next, count - 1);
            ++next;
        }

        if (member == bot)
            return index;
    }

    return 0;
}

void MimironStickyShiftIntoRange(Player* bot, std::vector<Position> const& slots, Unit* focus, float& shiftX,
                                 float& shiftY)
{
    MimironShiftIntoRange(slots, focus, shiftX, shiftY, ULDUAR_MIMIRON_SHIFT_SLACK);
    if (!bot || !focus)
        return;

    MimironState const* state = MimironStateOf(bot);
    if (state && state->fight.shiftFocusEntry == focus->GetEntry())
    {
        shiftX = state->fight.shiftX;
        shiftY = state->fight.shiftY;
    }
}

void UpdateMimironStickyShift(MimironFightState& state, std::vector<Position> const& slots, Unit* focus)
{
    float shiftX = 0.0f;
    float shiftY = 0.0f;
    MimironShiftIntoRange(slots, focus, shiftX, shiftY, ULDUAR_MIMIRON_SHIFT_SLACK);
    if (!focus)
        return;

    if (state.shiftFocusEntry == focus->GetEntry())
    {
        float const reach = MimironWedgeReach(focus);
        bool const inReach = std::all_of(slots.begin(), slots.end(),
                                         [&](Position const& slot)
                                         {
                                             return MimironSlotExcess(slot, focus, reach, state.shiftX,
                                                                      state.shiftY) <= 0.0f;
                                         });
        if (inReach && std::hypot(state.shiftX - shiftX, state.shiftY - shiftY) <= ULDUAR_MIMIRON_SHIFT_SLACK)
            return;
    }

    state.shiftFocusEntry = focus->GetEntry();
    state.shiftX = shiftX;
    state.shiftY = shiftY;
}

Position MimironPhase1CampSlot(Player* bot, Position const& anchor, Unit* focus, uint32 index,
                               uint32 count)
{
    MimironState const* state = MimironStateOf(bot);
    std::vector<Position> const slots =
        MimironPhase1CampSlots(anchor, focus, count, state ? state->fight.campTurn : 0.0f);
    return slots[std::min(index, count - 1)];
}

void UpdateMimironPhase1Camp(MimironFightState& state, PlayerbotAI* botAI, Player* bot, Unit* focus)
{
    Group* group = bot->GetGroup();
    uint32 const count = group ? CountMimironWedgeMembers(group) : 0;
    if (!count)
        return;

    UpdateMimironStackAnchor(state, botAI);
    UpdateMimironCampTurn(state, ULDUAR_MIMIRON_PHASE1_STACK_SPOTS[state.stackAnchor], focus, count);
}

Position const& GetMimironPhase1StackAnchor(PlayerbotAI* botAI, Player* bot)
{
    MimironState const* state = botAI && bot ? MimironStateOf(bot) : nullptr;
    return ULDUAR_MIMIRON_PHASE1_STACK_SPOTS[state ? state->fight.stackAnchor : 0];
}

float GetMimironWedgeCentreline(PlayerbotAI* /*botAI*/, Player* bot)
{
    float const east = ULDUAR_MIMIRON_ROOM_CENTER.GetAngle(
        ULDUAR_MIMIRON_PHASE3_STAGE.GetPositionX(), ULDUAR_MIMIRON_PHASE3_STAGE.GetPositionY());

    MimironState const* state = MimironStateOf(bot);
    return state && state->fight.wedgeAimedMs ? state->fight.wedgeBearing : east;
}

void UpdateMimironWedgeAim(MimironFightState& state, PlayerbotAI* botAI, Player* bot)
{
    float const east = ULDUAR_MIMIRON_ROOM_CENTER.GetAngle(
        ULDUAR_MIMIRON_PHASE3_STAGE.GetPositionX(), ULDUAR_MIMIRON_PHASE3_STAGE.GetPositionY());
    float const current = state.wedgeAimedMs ? state.wedgeBearing : east;

    Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001);
    if (!vx001)
        return;

    MimironBarrageWindow const window = GetMimironBarrageWindow(bot, vx001);
    if (!window.valid)
    {
        SettleMimironWedgeOffFire(botAI, bot, vx001, state, current);
        return;
    }

    if (window.untilLive <= 0.0f)
        return;

    if (state.wedgeAimedMs && GetMSTimeDiffToNow(state.wedgeAimedMs) < ULDUAR_MIMIRON_WEDGE_REAIM_MS)
        return;

    auto const onWedge = [&](float bearing)
    {
        return Position(ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX() +
                            ULDUAR_MIMIRON_SPREAD_RADIUS * std::cos(bearing),
                        ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY() +
                            ULDUAR_MIMIRON_SPREAD_RADIUS * std::sin(bearing),
                        ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ());
    };

    bool clear = true;
    for (float edge :
         {-ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE, 0.0f, ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE})
        clear = clear && IsMimironSpotBarrageSafe(vx001, window, onWedge(current + edge), 0.0f);

    if (clear)
        return;

    state.wedgeBearing =
        Position::NormalizeOrientation(window.lead + static_cast<float>(M_PI) - 0.5f * window.sweep);
    state.wedgeAimedMs = getMSTime();
}

bool MimironMeleeArcIndex(Group* group, Player* bot, bool phase4, uint32& index, uint32& count)
{
    index = 0;
    count = 0;
    if (!group)
        return false;

    bool found = false;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || PlayerbotAI::IsRanged(member) ||
            (phase4 && PlayerbotAI::IsMainTank(member)))
            continue;

        if (member == bot)
        {
            index = count;
            found = true;
        }

        ++count;
    }

    return found;
}

float MimironPhase2ClumpOffset(uint32 index, uint32 count)
{
    return index < (count + 1) / 2 ? -ULDUAR_MIMIRON_PHASE2_MELEE_HALF_ANGLE
                                   : ULDUAR_MIMIRON_PHASE2_MELEE_HALF_ANGLE;
}

MimironBurstSector GetMimironOtherGroupSector(PlayerbotAI* botAI, Player* bot, Unit* vx001)
{
    MimironBurstSector sector;
    if (!botAI || !bot || !vx001 || !IsMimironHardModeActive(botAI) || !IsMimironPhase2(botAI))
        return sector;

    bool const ranged = PlayerbotAI::IsRanged(bot);
    sector.valid = true;
    sector.centre = Position::NormalizeOrientation(GetMimironWedgeCentreline(botAI, bot) +
                                                   (ranged ? static_cast<float>(M_PI) : 0.0f));
    sector.halfWidth = (ranged ? ULDUAR_MIMIRON_PHASE2_MELEE_HALF_ANGLE + ULDUAR_MIMIRON_PHASE2_CLUMP_HALF_ANGLE
                               : ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE) +
                       ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE;
    return sector;
}

MimironBurstSector GetMimironOtherClumpSector(PlayerbotAI* botAI, Player* bot, Unit* vx001)
{
    MimironBurstSector sector;
    if (!botAI || !bot || !vx001 || PlayerbotAI::IsRanged(bot) || !IsMimironHardModeActive(botAI) ||
        !IsMimironPhase2(botAI))
        return sector;

    uint32 index = 0;
    uint32 count = 0;
    if (!MimironMeleeArcIndex(bot->GetGroup(), bot, false, index, count) || count < 2)
        return sector;

    sector.valid = true;
    sector.centre = Position::NormalizeOrientation(GetMimironWedgeCentreline(botAI, bot) +
                                                   static_cast<float>(M_PI) -
                                                   MimironPhase2ClumpOffset(index, count));
    sector.halfWidth = ULDUAR_MIMIRON_PHASE2_CLUMP_HALF_ANGLE + ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE;
    return sector;
}

MimironBurstSector GetMimironClumpBandSector(PlayerbotAI* botAI, Player* bot, Unit* vx001)
{
    MimironBurstSector sector = GetMimironOtherClumpSector(botAI, bot, vx001);
    if (!sector.valid)
        return sector;

    float const pi = static_cast<float>(M_PI);
    float const back = Position::NormalizeOrientation(GetMimironWedgeCentreline(botAI, bot) + pi);
    float off = Position::NormalizeOrientation(sector.centre - back);
    if (off > pi)
        off -= 2.0f * pi;

    float const flank = pi - ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE - ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE;
    float const inner = ULDUAR_MIMIRON_RAPID_BURST_HALF_ANGLE;
    sector.centre = Position::NormalizeOrientation(back + (off >= 0.0f ? 1.0f : -1.0f) * (flank - inner) / 2.0f);
    sector.halfWidth = (flank + inner) / 2.0f;
    return sector;
}

std::optional<float> GetMimironPhase2BombLean(PlayerbotAI* botAI, Player* bot, Unit* frostBomb)
{
    if (!botAI || !bot || !frostBomb)
        return std::nullopt;

    Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001);
    Group* group = bot->GetGroup();
    if (!vx001 || !group || !GetMimironClumpBandSector(botAI, bot, vx001).valid)
        return std::nullopt;

    float x = 0.0f;
    float y = 0.0f;
    uint32 healers = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || member->GetMapId() != bot->GetMapId() ||
            !PlayerbotAI::IsHeal(member))
            continue;

        x += member->GetPositionX();
        y += member->GetPositionY();
        ++healers;
    }

    if (!healers)
        return std::nullopt;

    float const pi = static_cast<float>(M_PI);
    float const away = frostBomb->GetAngle(bot);
    float off = Position::NormalizeOrientation(frostBomb->GetAngle(x / healers, y / healers) - away);
    if (off > pi)
        off -= 2.0f * pi;

    return Position::NormalizeOrientation(
        away + std::round(off / ULDUAR_MIMIRON_FLEE_FAN_STEP) * ULDUAR_MIMIRON_FLEE_FAN_STEP);
}

bool IsMimironSpotInSector(Unit* vx001, MimironBurstSector const& sector, Position const& dest)
{
    if (!vx001 || !sector.valid)
        return false;

    float const bearing = vx001->GetAngle(dest.GetPositionX(), dest.GetPositionY());
    float off = Position::NormalizeOrientation(bearing - sector.centre);
    if (off > static_cast<float>(M_PI))
        off -= 2.0f * static_cast<float>(M_PI);

    return std::fabs(off) < sector.halfWidth;
}
}
