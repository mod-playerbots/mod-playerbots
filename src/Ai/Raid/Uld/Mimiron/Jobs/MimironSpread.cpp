/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironSpread.h"
#include "MimironApproach.h"
#include "MimironCore.h"
#include "MimironDodges.h"
#include "MimironHandover.h"
#include "MimironHazards.h"
#include "MimironState.h"
#include "MimironTanks.h"
#include "MimironWedge.h"
#include "Playerbots.h"
#include <algorithm>

namespace UldMimiron
{
namespace
{
std::vector<Player*> Phase3Members(Player* bot)
{
    std::vector<Player*> members = Raiders(bot);
    std::erase_if(members, [](Player* member) { return !member->IsAlive() || !PlayerbotAI::IsRanged(member); });
    return members;
}

std::optional<MimironSlot> Phase3Slot(Player* bot, Unit* acu)
{
    std::vector<Player*> const members = Phase3Members(bot);
    if (members.empty())
        return std::nullopt;

    uint32 const count = static_cast<uint32>(members.size());
    uint32 const index = IndexOf(bot, members);
    std::vector<Position> const stands = RangedWedge(ULDUAR_MIMIRON_ROOM_CENTER, East(), count);
    Point const shift = StickyShift(bot, stands, acu);
    return MimironSlot{OnFloor({stands[index].GetPositionX() + shift.x, stands[index].GetPositionY() + shift.y})};
}

std::optional<MimironSlot> OpeningSlot(Player* bot)
{
    if (!IsWedgeMember(bot))
        return MimironSlot{ULDUAR_MIMIRON_PHASE1_TANK_SPOT};

    std::vector<Player*> const& members = WedgeMembers(bot);
    if (members.empty())
        return std::nullopt;

    uint32 const count = static_cast<uint32>(members.size());
    uint32 const index = IndexOf(bot, members);
    return MimironSlot{CampSlot(bot, nullptr, index, count)};
}

std::optional<MimironSlot> MeleeRingSlot(Player* bot, Unit* vx001, bool phase4)
{
    std::vector<Player*> const& arc = MeleeArc(bot, phase4);
    if (!std::ranges::count(arc, bot))
        return std::nullopt;

    uint32 const count = static_cast<uint32>(arc.size());
    uint32 const index = IndexOf(bot, arc);
    float const half = ULDUAR_MIMIRON_PHASE2_MELEE_HALF_ANGLE;
    float const offset =
        phase4 ? -half + 2.0f * half * (static_cast<float>(index) + 0.5f) / static_cast<float>(count)
               : ClumpOffset(index, count);
    return MimironSlot{Out(OnFloor(At(vx001)), WedgeCentreline(bot) + RAID_PI + offset,
                           vx001->GetCombatReach() + ULDUAR_MIMIRON_BARRAGE_MELEE_RING_MARGIN),
                       phase4 ? ULDUAR_MIMIRON_SPREAD_TOLERANCE : ULDUAR_MIMIRON_PHASE2_CLUMP_TOLERANCE};
}

std::optional<MimironSlot> Phase3MeleeSlot(Player* bot, Unit* acu, bool walkIn)
{
    if (walkIn)
        return MimironSlot{ULDUAR_MIMIRON_ROOM_CENTER};

    if (PlayerbotAI::IsTank(bot))
        return std::nullopt;

    if (CoreLanding(bot))
        return MimironSlot{OnFloor(At(acu))};

    bool const free = ViewOf(bot).AcuAirborne() && TargetsOf(bot, NPC_ASSAULT_BOT).empty() &&
                      TargetsOf(bot, NPC_JUNK_BOT).empty();
    Creature* const beam = free ? AssaultBeam(bot) : nullptr;
    return beam ? std::optional(MimironSlot{OnFloor(At(beam))}) : std::nullopt;
}

std::optional<MimironSlot> AerialUnitSlot(Player* bot, Unit* acu, bool walkIn)
{
    if (ViewOf(bot).mainTank)
        return MimironSlot{ULDUAR_MIMIRON_ROOM_CENTER};

    if (IsBombTank(bot))
        return MimironSlot{OnFloor(ClampToRoom(Ahead(At(acu), East() + ULDUAR_MIMIRON_BOMB_TANK_BEARING,
                                                     ULDUAR_MIMIRON_BOMB_TANK_DISTANCE)))};

    return ViewOf(bot).ranged ? Phase3Slot(bot, acu) : Phase3MeleeSlot(bot, acu, walkIn);
}

Position Phase4TankSpot(Player* bot)
{
    MimironState const* state = MimironStateOf(bot);
    return state && state->fight.tankSpotPickedMs ? state->fight.tankSpot : ULDUAR_MIMIRON_PHASE4_TANK_SPOT;
}

std::optional<MimironSlot> RangedSlot(Player* bot, Unit* focus, bool phase1)
{
    std::vector<Player*> const& members = WedgeMembers(bot);
    if (members.empty())
        return std::nullopt;

    uint32 const count = static_cast<uint32>(members.size());
    uint32 index = IndexOf(bot, members);
    bool const firefighter = ViewOf(bot).firefighter;
    if (phase1 && firefighter)
        return MimironSlot{CampSlot(bot, focus, index, count)};

    Position const anchor = OnFloor(ClampToRoom(At(focus)));
    if (!firefighter)
        return MimironSlot{Out(anchor, 2.0f * RAID_PI * index / count, ULDUAR_MIMIRON_SPREAD_RADIUS)};

    index = FirefighterWedgeIndex(bot, members);
    return MimironSlot{RangedWedge(anchor, WedgeCentreline(bot), count)[index]};
}

std::optional<MimironSlot> DeriveSlot(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    if (!view.nearRoom || !bot->GetGroup())
        return std::nullopt;

    Unit* focus = view.Focus();
    bool const staging = !focus;
    bool walkIn = false;
    if (staging)
    {
        switch (HandoverStepOf(bot))
        {
            case MimironHandoverStep::Hold:
            case MimironHandoverStep::Late:    return HoldSlot(bot);
            case MimironHandoverStep::Pocket:  return PocketSlot(bot);
            case MimironHandoverStep::Opening: return OpeningSlot(bot);
            case MimironHandoverStep::WalkIn:  walkIn = true; break;
            default: break;
        }

        focus = StagingFocus(bot);
        if (!focus)
            return std::nullopt;
    }

    bool const phase4 = staging ? focus->GetEntry() == NPC_VX001 && focus->GetVehicleBase() : view.phase4;
    if (view.mainTank && phase4)
    {
        Unit* const holder = view.mkII ? view.mkII->GetVictim() : nullptr;
        if (holder && holder != bot)
            return std::nullopt;

        return MimironSlot{staging || !view.firefighter ? ULDUAR_MIMIRON_PHASE4_TANK_SPOT : Phase4TankSpot(bot)};
    }

    if (staging && !walkIn)
        return std::nullopt;

    if (focus->GetEntry() == NPC_AERIAL_COMMAND_UNIT)
        return AerialUnitSlot(bot, focus, walkIn);

    bool const phase1 = !phase4 && focus->GetEntry() == NPC_LEVIATHAN_MKII;
    if (view.mainTank && phase1)
    {
        if (view.firefighter && !TankDragReady(bot))
            return std::nullopt;

        return MimironSlot{view.firefighter ? ULDUAR_MIMIRON_PHASE1_TANK_SPOT : ULDUAR_MIMIRON_ROOM_CENTER};
    }

    if (view.ranged)
        return RangedSlot(bot, focus, phase1);

    return view.firefighter && focus->GetEntry() == NPC_VX001 && (phase4 || !focus->GetVehicleBase())
               ? MeleeRingSlot(bot, focus, phase4)
               : std::nullopt;
}

void UpdatePhase4TankSpot(MimironFightState& state, Player* bot)
{
    if (!ScanDue(state.tankSpotScanMs, ULDUAR_MIMIRON_SCAN_INTERVAL_MS))
        return;

    state.tankSpotScanMs = getMSTime();
    if (!ScanDue(state.tankSpotPickedMs, ULDUAR_MIMIRON_PHASE4_TANK_HOLD_MS) || BarrageUp(ViewOf(bot).vx001))
        return;

    auto const fire = [&](Position const& spot)
    { return CountNear(FloorOf(bot).flames, PointOf(spot), ULDUAR_MIMIRON_PHASE4_TANK_CLEAR_RADIUS); };

    Position const live = state.tankSpotPickedMs ? state.tankSpot : ULDUAR_MIMIRON_PHASE4_TANK_SPOT;
    uint32 const liveFire = fire(live);
    if (liveFire <= ULDUAR_MIMIRON_PHASE4_TANK_FIRE_LIMIT)
        return;

    std::vector<Position> candidates = {ULDUAR_MIMIRON_PHASE4_TANK_SPOT};
    for (float ring : ULDUAR_MIMIRON_PHASE4_TANK_RINGS)
        for (uint32 i = 0; i < ULDUAR_MIMIRON_PHASE4_TANK_BEARINGS; ++i)
            candidates.push_back(Out(ULDUAR_MIMIRON_ROOM_CENTER,
                                     2.0f * RAID_PI * static_cast<float>(i) / ULDUAR_MIMIRON_PHASE4_TANK_BEARINGS,
                                     ring));

    Position picked = live;
    MimironFirePick best{liveFire};
    for (Position const& candidate : candidates)
        if (best.Better(fire(candidate), live.GetExactDist2d(candidate)))
            picked = candidate;

    if (best.fire + ULDUAR_MIMIRON_PHASE4_TANK_FIRE_MARGIN > liveFire)
        return;

    state.tankSpot = picked;
    state.tankSpotPickedMs = getMSTime();
}

std::vector<uint32> MechsInSight(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    std::vector<uint32> mechs;
    for (ObjectGuid const& guid : AI_VALUE(GuidVector, "possible targets"))
    {
        Unit* unit = AiOf(bot)->GetUnit(guid);
        uint32 const entry = unit && unit->IsAlive() ? unit->GetEntry() : 0;
        if (entry == NPC_LEVIATHAN_MKII || entry == NPC_VX001 || entry == NPC_AERIAL_COMMAND_UNIT)
            mechs.push_back(entry);
    }

    return mechs;
}
}

std::optional<MimironSlot> const& SlotOf(Player* bot)
{
    return Once(ViewOf(bot).slot, [bot] { return DeriveSlot(bot); });
}

void UpdateSpread(MimironFightState& state, Player* bot)
{
    MimironView const& view = ViewOf(bot);
    bool const placed = view.nearRoom && bot->GetGroup();
    Unit* const holder = view.mkII ? view.mkII->GetVictim() : nullptr;

    if (view.firefighter && view.mkII && !view.vx001 && !view.phase4)
    {
        if (view.mainTank && (placed || (!view.acu && holder == bot)))
            UpdateTankDrag(state, bot);

        if (placed && !view.mainTank && view.ranged)
            UpdateCamp(state, bot);
    }

    if (placed && view.Phase3() && !view.mainTank && view.ranged && !IsBombTank(bot))
        if (uint32 const count = static_cast<uint32>(Phase3Members(bot).size()))
            UpdateStickyShift(state, RangedWedge(ULDUAR_MIMIRON_ROOM_CENTER, East(), count), view.acu);

    if (placed && view.firefighter && view.mainTank && view.phase4 && (!holder || holder == bot))
        UpdatePhase4TankSpot(state, bot);

    if (view.firefighter && view.vx001 && ((placed && !(view.mainTank && view.phase4)) || view.Phase2()))
        UpdateWedgeAim(state, bot);
}

bool FormationHeld(Player* bot)
{
    if (BarrageUp(ViewOf(bot).vx001))
        return true;

    std::optional<MimironSlot> const& slot = SlotOf(bot);
    return slot && bot->GetExactDist2d(slot->at) <= slot->tolerance;
}

bool HasSlot(Player* bot) { return SlotOf(bot).has_value(); }

bool ReachesForFlier(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    return view.phase4 && !view.ranged && view.acu && !view.AcuGrounded() && CurrentTargetOf(bot) == view.acu &&
           HasSlot(bot);
}

bool SpreadWalkDue(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    std::optional<MimironSlot> const& slot = SlotOf(bot);
    if (!slot || bot->GetExactDist2d(slot->at) <= slot->tolerance || ShockWaits(bot))
        return false;

    Point const at = PointOf(slot->at);
    if (InBarrage(bot) || !BarrageSafe(view.vx001, BarrageOf(bot), at, TravelSeconds(bot, at)))
        return false;

    bool const anchored = TankAnchored(bot);
    if (anchored ? !LegBombSafe(At(bot), FloorOf(bot), at) || !LegRocketSafe(At(bot), FloorOf(bot), at)
                 : ApproachesOf(bot).empty())
        return false;

    return (!anchored && ApproachesOf(bot).front().kept) || !InSector(view.vx001, BurstOf(bot), at);
}

bool WalkToSlot(MimironMover& mover, Player* bot)
{
    if (!SpreadWalkDue(bot))
        return false;

    Position const slot = SlotOf(bot)->at;
    if (TankAnchored(bot))
        return mover.Leg(slot);

    mover.UpdateMovementState();
    bool const canIssue = !mover.IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT);
    for (MimironApproach const& approach : ApproachesOf(bot))
    {
        if (!approach.overMines && canIssue &&
            !mover.IsDuplicateMove(approach.dest.GetPositionX(), approach.dest.GetPositionY(),
                                   approach.dest.GetPositionZ()) &&
            !PathMineSafe(bot, FloorOf(bot), approach.dest))
            continue;

        MoveOutcome const outcome = mover.TryLeg(approach.dest);
        if (outcome == MoveOutcome::NoPath)
            continue;

        if (outcome != MoveOutcome::Issued)
            return false;

        NoteMimironLeg(bot, {approach, PointOf(slot), LastMoveMs(bot)});
        return true;
    }

    return false;
}

bool DisperseSet(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return AI_VALUE(float, "disperse distance") >= 0.0f;
}

bool DisperseResetDue(Player* bot)
{
    return bot->GetMapId() == ULDUAR_MAP_ID && DisperseSet(bot) && MechsInSight(bot).empty();
}

bool ResetDisperse(Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    RESET_AI_VALUE(float, "disperse distance");
    return false;
}

bool DisperseDue(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    return view.ranged && view.MkIIAlone() &&
           AI_VALUE(float, "disperse distance") != ULDUAR_MIMIRON_DISPERSE_DISTANCE &&
           MechsInSight(bot) == std::vector<uint32>{NPC_LEVIATHAN_MKII};
}

bool SetDisperse(RaidWalkAction& /*walk*/, Player* bot)
{
    AiObjectContext* context = AiOf(bot)->GetAiObjectContext();
    if (DisperseDue(bot))
        SET_AI_VALUE(float, "disperse distance", ULDUAR_MIMIRON_DISPERSE_DISTANCE);

    return false;
}
}
