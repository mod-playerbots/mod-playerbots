/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironSpread.h"

#include <cmath>
#include <cstdio>
#include <string>

#include "AiObjectContext.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "MimironApproach.h"
#include "MimironHandover.h"
#include "MimironHazards.h"
#include "MimironState.h"
#include "MimironTanks.h"
#include "MimironWedge.h"
#include "Player.h"
#include "PlayerbotAI.h"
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
Position MimironBombTankSpot(Unit* aerialCommandUnit)
{
    float const bearing = Position::NormalizeOrientation(
        ULDUAR_MIMIRON_ROOM_CENTER.GetAngle(ULDUAR_MIMIRON_PHASE3_STAGE.GetPositionX(),
                                            ULDUAR_MIMIRON_PHASE3_STAGE.GetPositionY()) +
        ULDUAR_MIMIRON_BOMB_TANK_BEARING);
    return ClampMimironAnchorToRoom(
        Position(aerialCommandUnit->GetPositionX() + ULDUAR_MIMIRON_BOMB_TANK_DISTANCE * std::cos(bearing),
                 aerialCommandUnit->GetPositionY() + ULDUAR_MIMIRON_BOMB_TANK_DISTANCE * std::sin(bearing),
                 ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ()));
}

std::vector<Position> MimironPhase3Slots(Player* bot, Group* group, uint32& index, uint32& count)
{
    index = 0;
    count = 0;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !PlayerbotAI::IsRanged(member))
            continue;

        if (member == bot)
            index = count;

        ++count;
    }

    std::vector<Position> slots;
    if (count == 0)
        return slots;

    uint32 const rows = MimironRangedWedgeRows(count);

    Position const& anchor = ULDUAR_MIMIRON_ROOM_CENTER;
    float const centreline = ULDUAR_MIMIRON_ROOM_CENTER.GetAngle(
        ULDUAR_MIMIRON_PHASE3_STAGE.GetPositionX(), ULDUAR_MIMIRON_PHASE3_STAGE.GetPositionY());

    slots.reserve(count);
    for (uint32 i = 0; i < count; ++i)
    {
        float radius = 0.0f;
        float offset = 0.0f;
        MimironWedgeSlot(ULDUAR_MIMIRON_PHASE3_MIN_RADIUS, rows, i, count,
                         ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE, ULDUAR_MIMIRON_PHASE3_SPACING, radius,
                         offset);

        float const bearing = Position::NormalizeOrientation(centreline + offset);
        slots.emplace_back(anchor.GetPositionX() + radius * std::cos(bearing),
                           anchor.GetPositionY() + radius * std::sin(bearing),
                           ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ());
    }

    return slots;
}

bool GetMimironPhase3Slot(Player* bot, Group* group, Unit* focus, Position& out, uint32& index,
                          uint32& count)
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    std::vector<Position> const slots = MimironPhase3Slots(bot, group, index, count);
    if (slots.empty())
        return false;

    float shiftX = 0.0f;
    float shiftY = 0.0f;
    MimironStickyShiftIntoRange(bot, slots, focus, shiftX, shiftY);

    Position const& mine = slots[std::min(index, count - 1)];
    out = Position(mine.GetPositionX() + shiftX, mine.GetPositionY() + shiftY, mine.GetPositionZ());
    return true;
}

void UpdateMimironPhase3Shift(MimironFightState& state, Player* bot, Unit* focus)
{
    uint32 index = 0;
    uint32 count = 0;
    std::vector<Position> const slots = MimironPhase3Slots(bot, bot->GetGroup(), index, count);
    if (!slots.empty())
        UpdateMimironStickyShift(state, slots, focus);
}

Position GetMimironPhase4TankSpot(Player* bot)
{
    MimironState const* state = MimironStateOf(bot);
    return state && state->fight.tankSpotPickedMs ? state->fight.tankSpot : ULDUAR_MIMIRON_PHASE4_TANK_SPOT;
}

void UpdateMimironPhase4TankSpot(MimironFightState& state, PlayerbotAI* botAI)
{
    Position const live = state.tankSpotPickedMs ? state.tankSpot : ULDUAR_MIMIRON_PHASE4_TANK_SPOT;

    if (state.tankSpotScanMs &&
        GetMSTimeDiffToNow(state.tankSpotScanMs) < ULDUAR_MIMIRON_OBS_SCAN_INTERVAL_MS)
        return;

    state.tankSpotScanMs = getMSTime();

    if (state.tankSpotPickedMs &&
        GetMSTimeDiffToNow(state.tankSpotPickedMs) < ULDUAR_MIMIRON_PHASE4_TANK_HOLD_MS)
        return;

    if (Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001))
    {
        if (GetMimironSpinningUpSeconds(vx001) >= 0.0f ||
            vx001->HasAura(SPELL_P3WX2_LASER_BARRAGE_AURA_1) ||
            vx001->HasAura(SPELL_P3WX2_LASER_BARRAGE_AURA_2))
            return;
    }

    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);
    auto const fireNear = [&hazards](Position const& spot)
    {
        uint32 count = 0;
        for (Position const& flame : hazards.flames)
            if (spot.GetExactDist2d(flame.GetPositionX(), flame.GetPositionY()) <=
                ULDUAR_MIMIRON_PHASE4_TANK_CLEAR_RADIUS)
                ++count;

        return count;
    };

    uint32 const liveFire = fireNear(live);
    if (liveFire <= ULDUAR_MIMIRON_PHASE4_TANK_FIRE_LIMIT)
        return;

    Position best = live;
    uint32 bestFire = liveFire;
    auto const consider = [&](Position const& candidate)
    {
        uint32 const fire = fireNear(candidate);
        if (fire < bestFire ||
            (fire == bestFire && live.GetExactDist2d(candidate) < live.GetExactDist2d(best)))
        {
            best = candidate;
            bestFire = fire;
        }
    };

    consider(ULDUAR_MIMIRON_PHASE4_TANK_SPOT);
    for (float ring : ULDUAR_MIMIRON_PHASE4_TANK_RINGS)
    {
        for (uint32 i = 0; i < ULDUAR_MIMIRON_PHASE4_TANK_BEARINGS; ++i)
        {
            float const bearing = 2.0f * static_cast<float>(M_PI) * static_cast<float>(i) /
                                  static_cast<float>(ULDUAR_MIMIRON_PHASE4_TANK_BEARINGS);
            consider(Position(ULDUAR_MIMIRON_ROOM_CENTER.GetPositionX() + ring * std::cos(bearing),
                              ULDUAR_MIMIRON_ROOM_CENTER.GetPositionY() + ring * std::sin(bearing),
                              ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ()));
        }
    }

    if (bestFire + ULDUAR_MIMIRON_PHASE4_TANK_FIRE_MARGIN > liveFire)
        return;

    state.tankSpot = best;
    state.tankSpotPickedMs = getMSTime();
}

uint32 MimironWedgeMemberIndex(Group* group, Player* bot, uint32& index)
{
    uint32 count = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!IsMimironWedgeMember(member))
            continue;

        if (member == bot)
            index = count;

        ++count;
    }

    return count;
}

bool GetMimironOpeningSlot(PlayerbotAI* botAI, Player* bot, Group* group, Position& out, uint32& index,
                           uint32& count)
{
    if (!IsMimironWedgeMember(bot))
    {
        out = ULDUAR_MIMIRON_PHASE1_TANK_SPOT;
        return true;
    }

    count = MimironWedgeMemberIndex(group, bot, index);
    if (count == 0)
        return false;

    out = MimironPhase1CampSlot(bot, GetMimironPhase1StackAnchor(botAI, bot), nullptr, index, count);
    return true;
}

bool DeriveMimironSpreadSlot(PlayerbotAI* botAI, Player* bot, Position& out, float& tolerance)
{
    uint32 index = 0;
    uint32 count = 0;
    tolerance = ULDUAR_MIMIRON_SPREAD_TOLERANCE;

    if (!botAI || !bot)
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    Unit* focus = GetMimironRingFocus(botAI);
    bool const staging = focus == nullptr;
    bool walkIn = false;
    if (staging)
    {
        MimironHandoverStep const step = CachedMimironHandoverStep(bot);
        if (step == MimironHandoverStep::Hold || step == MimironHandoverStep::Late)
            return GetMimironHoldSlot(bot, group, out, index, count);

        if (step == MimironHandoverStep::Pocket)
            return GetMimironPocketSlot(bot, group, out, index, count);

        if (step == MimironHandoverStep::Opening)
            return GetMimironOpeningSlot(botAI, bot, group, out, index, count);

        walkIn = step == MimironHandoverStep::WalkIn;
        focus = GetMimironStagingFocus(bot);
    }

    if (!focus)
        return false;

    bool const phase4 = staging ? focus->GetEntry() == NPC_VX001 && focus->GetVehicleBase() != nullptr
                                : IsMimironPhase4(bot);

    if (PlayerbotAI::IsMainTank(bot) && phase4)
    {
        if (!staging)
        {
            Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);
            if (leviathanMkII && leviathanMkII->GetVictim() && leviathanMkII->GetVictim() != bot)
                return false;
        }

        out = staging || !IsMimironHardModeActive(botAI) ? ULDUAR_MIMIRON_PHASE4_TANK_SPOT
                                                         : GetMimironPhase4TankSpot(bot);
        return true;
    }

    if (staging && !walkIn)
        return false;

    if (PlayerbotAI::IsMainTank(bot) && focus->GetEntry() == NPC_AERIAL_COMMAND_UNIT)
    {
        out = ULDUAR_MIMIRON_ROOM_CENTER;
        return true;
    }

    if (focus->GetEntry() == NPC_AERIAL_COMMAND_UNIT && IsMimironBombTank(botAI, bot))
    {
        out = MimironBombTankSpot(focus);
        return true;
    }

    if (focus->GetEntry() == NPC_AERIAL_COMMAND_UNIT)
    {
        if (GetMimironPhase3Slot(bot, group, focus, out, index, count))
            return true;

        return walkIn && GetMimironPocketSlot(bot, group, out, index, count);
    }

    bool const phase1 = !phase4 && focus->GetEntry() == NPC_LEVIATHAN_MKII;
    bool const firefighter = IsMimironHardModeActive(botAI);

    if (PlayerbotAI::IsMainTank(bot) && phase1)
    {
        if (firefighter && !IsMimironTankDragReady(botAI, bot))
            return false;

        out = firefighter ? ULDUAR_MIMIRON_PHASE1_TANK_SPOT : ULDUAR_MIMIRON_ROOM_CENTER;
        return true;
    }

    if (firefighter && focus->GetEntry() == NPC_VX001 && (phase4 || !focus->GetVehicleBase()) &&
        !PlayerbotAI::IsRanged(bot))
    {
        if (!MimironMeleeArcIndex(group, bot, phase4, index, count))
            return false;

        float const half = ULDUAR_MIMIRON_PHASE2_MELEE_HALF_ANGLE;
        float const offset =
            phase4 ? -half + 2.0f * half * (static_cast<float>(index) + 0.5f) / static_cast<float>(count)
                   : MimironPhase2ClumpOffset(index, count);
        if (!phase4)
            tolerance = ULDUAR_MIMIRON_PHASE2_CLUMP_TOLERANCE;

        float const bearing = Position::NormalizeOrientation(GetMimironWedgeCentreline(botAI, bot) +
                                                             static_cast<float>(M_PI) + offset);
        float const radius = focus->GetCombatReach() + ULDUAR_MIMIRON_BARRAGE_MELEE_RING_MARGIN;
        out = Position(focus->GetPositionX() + radius * std::cos(bearing),
                       focus->GetPositionY() + radius * std::sin(bearing),
                       ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ());
        return true;
    }

    if (!PlayerbotAI::IsRanged(bot))
        return false;

    count = MimironWedgeMemberIndex(group, bot, index);
    if (count == 0)
        return false;

    if (phase1 && firefighter)
    {
        out = MimironPhase1CampSlot(bot, GetMimironPhase1StackAnchor(botAI, bot), focus, index, count);
        return true;
    }

    Position const anchor = ClampMimironAnchorToRoom(Position(
        focus->GetPositionX(), focus->GetPositionY(), ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ()));

    if (firefighter)
    {
        uint32 const rows = MimironRangedWedgeRows(count);
        index = MimironHardModeWedgeIndex(group, bot, rows, count);

        float radius = 0.0f;
        float offset = 0.0f;
        MimironWedgeSlot(ULDUAR_MIMIRON_PHASE3_MIN_RADIUS, rows, index, count,
                         ULDUAR_MIMIRON_PHASE3_WEDGE_HALF_ANGLE, ULDUAR_MIMIRON_PHASE3_SPACING, radius,
                         offset);

        float const bearing =
            Position::NormalizeOrientation(GetMimironWedgeCentreline(botAI, bot) + offset);

        out = Position(anchor.GetPositionX() + radius * cos(bearing),
                       anchor.GetPositionY() + radius * sin(bearing),
                       ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ());
        return true;
    }

    float const angle = 2.0f * static_cast<float>(M_PI) * index / count;
    out = Position(anchor.GetPositionX() + ULDUAR_MIMIRON_SPREAD_RADIUS * cos(angle),
                   anchor.GetPositionY() + ULDUAR_MIMIRON_SPREAD_RADIUS * sin(angle),
                   ULDUAR_MIMIRON_ROOM_CENTER.GetPositionZ());
    return true;
}
}

float GetMimironPhase1DisperseDistance(PlayerbotAI* /*botAI*/)
{
    return ULDUAR_MIMIRON_DISPERSE_DISTANCE;
}

bool GetMimironSpreadSlot(PlayerbotAI* botAI, Player* bot, Position& out)
{
    float tolerance = 0.0f;
    return GetMimironSpreadSlot(botAI, bot, out, tolerance);
}

bool GetMimironSpreadSlot(PlayerbotAI* botAI, Player* bot, Position& out, float& tolerance)
{
    tolerance = ULDUAR_MIMIRON_SPREAD_TOLERANCE;
    if (!IsNearMimironRoom(bot))
        return false;

    UldTargetReadScope const share(botAI);
    return DeriveMimironSpreadSlot(botAI, bot, out, tolerance);
}

void UpdateMimironSpread(MimironFightState& state, PlayerbotAI* botAI, Player* bot)
{
    bool const placed = IsNearMimironRoom(bot) && bot->GetGroup();
    bool const firefighter = IsMimironHardModeActive(botAI);
    bool const mainTank = PlayerbotAI::IsMainTank(bot);
    bool const ranged = PlayerbotAI::IsRanged(bot);
    bool const phase4 = IsMimironPhase4(bot);
    Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);
    Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001);
    Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);

    if (firefighter && leviathanMkII && !vx001 && !phase4)
    {
        if (mainTank && (placed || (!aerialCommandUnit && leviathanMkII->GetVictim() == bot)))
            UpdateMimironTankDrag(state, botAI, bot);

        if (placed && !mainTank && ranged)
            UpdateMimironPhase1Camp(state, botAI, bot, leviathanMkII);
    }

    if (placed && aerialCommandUnit && !leviathanMkII && !vx001 && !mainTank && ranged &&
        !IsMimironBombTank(botAI, bot))
        UpdateMimironPhase3Shift(state, bot, aerialCommandUnit);

    if (placed && firefighter && mainTank && phase4 && (leviathanMkII || vx001 || aerialCommandUnit) &&
        (!leviathanMkII || !leviathanMkII->GetVictim() || leviathanMkII->GetVictim() == bot))
        UpdateMimironPhase4TankSpot(state, botAI);

    if (firefighter && vx001 && ((placed && !(mainTank && phase4)) || IsMimironPhase2(botAI)))
        UpdateMimironWedgeAim(state, botAI, bot);
}

bool IsMimironDisperseResetDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (bot->GetMapId() != ULDUAR_MAP_ID || AI_VALUE(float, "disperse distance") < 0.0f)
        return false;

    for (auto const& guid : AI_VALUE(GuidVector, "possible targets"))
    {
        Unit* target = botAI->GetUnit(guid);
        if (!target || !target->IsAlive())
            continue;

        uint32 const entry = target->GetEntry();
        if (entry == NPC_LEVIATHAN_MKII || entry == NPC_VX001 || entry == NPC_AERIAL_COMMAND_UNIT)
            return false;
    }

    return true;
}

bool IsMimironPhase1DisperseDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* leviathanMkII = nullptr;

    GuidVector targets = AI_VALUE(GuidVector, "possible targets");
    for (ObjectGuid const& guid : targets)
    {
        Unit* target = botAI->GetUnit(guid);
        if (!target || !target->IsAlive())
            continue;

        if (target->GetEntry() == NPC_LEVIATHAN_MKII)
            leviathanMkII = target;
        else if (target->GetEntry() == NPC_VX001)
            return false;
        else if (target->GetEntry() == NPC_AERIAL_COMMAND_UNIT)
            return false;
    }

    if (!leviathanMkII || !leviathanMkII->IsAlive())
        return false;

    return AI_VALUE(float, "disperse distance") != GetMimironPhase1DisperseDistance(botAI);
}

bool IsMimironSpreadWalkDue(PlayerbotAI* botAI, Player* bot)
{
    Position slot;
    float tolerance = 0.0f;
    if (!GetMimironSpreadSlot(botAI, bot, slot, tolerance))
        return false;

    if (bot->GetExactDist2d(slot.GetPositionX(), slot.GetPositionY()) <= tolerance)
        return false;

    if (Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001))
    {
        MimironBarrageWindow const window = GetMimironBarrageWindow(bot, vx001);
        if (window.valid)
        {
            float const speed = bot->GetSpeed(MOVE_RUN);
            float const travel =
                speed > 0.0f ? bot->GetExactDist2d(slot.GetPositionX(), slot.GetPositionY()) / speed
                             : 0.0f;

            if (!IsMimironSpotBarrageSafe(vx001, window, bot->GetPosition(), 0.0f) ||
                !IsMimironSpotBarrageSafe(vx001, window, slot, travel))
                return false;
        }
    }

    if (IsMimironTankAnchorSlot(botAI, bot))
    {
        if (!IsMimironLegBombSafe(bot->GetPosition(), GetMimironFirefighterHazards(botAI), slot) ||
            !IsMimironLegRocketSafe(bot->GetPosition(), GetMimironMarkers(botAI).rockets, slot))
            return false;
    }
    else if (GetMimironSlotApproaches(botAI, bot, slot, GetMimironFirefighterHazards(botAI)).empty())
        return false;

    if (Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001))
    {
        MimironRapidBurstWindow const burst = GetMimironRapidBurstWindow(botAI, bot, vx001);
        if (!IsMimironSpotRapidBurstSafe(vx001, burst, slot))
            return false;
    }

    return true;
}
}
