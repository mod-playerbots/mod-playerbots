/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsActions.h"

#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "EncounterHelpers.h"
#include "IcehowlCharge.h"
#include "JormungarsMoves.h"
#include "JormungarsPools.h"
#include "JormungarsSpots.h"
#include "JormungarsTanks.h"
#include "JormungarsThreat.h"
#include "JormungarsToxin.h"
#include "LastMovementValue.h"
#include "NorthrendBeastsTanks.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCData.h"
#include "Unit.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCNorthrendBeasts;
using namespace EncounterHelpers;

namespace
{
constexpr float APPROACH_ARRIVE = 1.0f;
constexpr float APPROACH_REAIM_DISTANCE = 3.0f;
constexpr float SWEEP_RADIUS = 30.0f;
constexpr float WALK_SPOT_TOLERANCE = 0.5f;
constexpr uint32 WALK_STALL_MS = 500;

char const* const CLASS_TAUNTS[] = {"taunt", "hand of reckoning", "dark command", "growl"};

bool TryClassTaunt(PlayerbotAI* botAI, Player* bot, Unit* worm)
{
    for (char const* taunt : CLASS_TAUNTS)
    {
        if (!botAI->CanCastSpell(taunt, worm))
            continue;

        uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", taunt)->Get();
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (info && bot->IsWithinCombatRange(worm, bot->GetSpellMaxRangeForTarget(worm, info)) &&
            bot->IsWithinLOSInMap(worm))
            return CastClassTaunt(botAI, worm);
    }

    return false;
}

bool BookedOn(LastMovement const& last, Position const& spot)
{
    return std::fabs(last.lastMoveShort.GetPositionX() - spot.GetPositionX()) <= WALK_SPOT_TOLERANCE &&
           std::fabs(last.lastMoveShort.GetPositionY() - spot.GetPositionY()) <= WALK_SPOT_TOLERANCE;
}

void DropForeignBooking(LastMovement& last, Position const& own, MovementPriority upTo)
{
    if (last.msTime && last.priority <= upTo && !BookedOn(last, own))
        last.clear();
}
}

bool NorthrendWormsTankHoldAction::Execute(Event /*event*/)
{
    Unit* worm = GetBeastOfDuty(botAI, _duty);
    if (!worm)
    {
        _walking = WalkKind::None;
        return false;
    }

    bool const mobile = _duty == BeastsTankDuty::WormMobile;

    if (IsWormSubmerged(worm))
        return ApproachSubmerged(worm);

    if (_walking == WalkKind::Approach)
        _walking = WalkKind::None;

    if (worm->GetVictim() != bot && !(mobile && IsWormSpewingAtOtherTank(botAI, worm)) &&
        TryClassTaunt(botAI, bot, worm))
        return true;

    if (AI_VALUE(Unit*, "current target") != worm)
        return Attack(worm);

    return mobile && DragOffHazards(worm);
}

bool NorthrendWormsTankHoldAction::ApproachSubmerged(Unit* worm)
{
    float const stand = IsWormMobile(worm) ? WORM_TAUNT_STAND : WORM_STATIONARY_MELEE_RANGE - 2.0f;

    Position chargeStart;
    Position chargeEnd;
    if (bot->GetExactDist2d(worm) <= stand + APPROACH_ARRIVE || IcehowlChargeLatched(botAI, chargeStart, chargeEnd))
    {
        _walking = WalkKind::None;
        return false;
    }

    if (WalkInFlight(WalkKind::Approach) && worm->GetExactDist2d(_approachFrom) < APPROACH_REAIM_DISTANCE)
        return true;

    float const angle = worm->GetAngle(bot);
    Position const spot(worm->GetPositionX() + stand * std::cos(angle),
                        worm->GetPositionY() + stand * std::sin(angle), worm->GetPositionZ());
    if (!WalkTo(WalkKind::Approach, spot))
        return false;

    _approachFrom = worm->GetPosition();
    return true;
}

bool NorthrendWormsTankHoldAction::DragOffHazards(Unit* worm)
{
    if (IsWormSpewing(botAI, worm))
    {
        if (WalkInFlight(WalkKind::Drag))
        {
            bot->StopMoving();
            AI_VALUE(LastMovement&, "last movement").clear();
        }

        _walking = WalkKind::None;
        return false;
    }

    Position chargeStart;
    Position chargeEnd;
    WormDragPlan plan;
    if (IcehowlChargeLatched(botAI, chargeStart, chargeEnd) || !GetMobileWormDrag(botAI, worm, plan))
    {
        _walking = WalkKind::None;
        return false;
    }

    Position const* inFlight = WalkInFlight(WalkKind::Drag);
    if (inFlight && ClearOfCircles(plan.poolsOnly, *inFlight))
        return true;

    if (!inFlight && MobileWormDragWaits(botAI))
        return false;

    HazardSweepCache sweep;
    Position spot;
    auto const search = [&](std::vector<HazardCircle> hazards, bool onEdge)
    {
        if (spot != Position() || (onEdge && !plan.edge))
            return;

        hazards.emplace_back(bot->GetPosition(), FEET_CLEARANCE);
        spot = FindNearestPositionClearOfHazards(bot, hazards, SWEEP_RADIUS, SWEEP_DISTANCE_STEP, SWEEP_ANGLE_STEP,
                                                 &plan.preferNear, onEdge ? OnWormEdge : OnWormFloor, &sweep);
    };

    search(plan.hazards, true);
    search(plan.hazards, false);
    search(plan.poolsOnly, true);
    search(plan.poolsOnly, false);
    if (spot == Position())
        return false;

    return WalkTo(WalkKind::Drag, spot);
}

bool NorthrendWormsTankHoldAction::BookedOnWalkSpot()
{
    return BookedOn(AI_VALUE(LastMovement&, "last movement"), _walkSpot);
}

Position const* NorthrendWormsTankHoldAction::WalkInFlight(WalkKind kind)
{
    if (_walking != kind || !BookedOnWalkSpot())
        return nullptr;

    if (!bot->isMoving() && getMSTimeDiff(_walkIssuedMs, getMSTime()) >= WALK_STALL_MS)
        return nullptr;

    return &_walkSpot;
}

bool NorthrendWormsTankHoldAction::WalkTo(WalkKind kind, Position const& spot)
{
    if (bot->IsMovementPreventedByCasting())
        return false;

    if (BookedOnWalkSpot())
        AI_VALUE(LastMovement&, "last movement").clear();

    _walkSpot = spot;
    _walking = kind;
    _walkIssuedMs = getMSTime();
    return MoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false,
                  false, false, MovementPriority::MOVEMENT_COMBAT);
}

Player* NorthrendWormsRedirectThreatAction::GetRedirectTank()
{
    Player* holder = nullptr;
    return GetWormRedirectTarget(botAI, holder) ? holder : nullptr;
}

Unit* NorthrendWormsRedirectThreatAction::GetThreatDumpTarget()
{
    Player* holder = nullptr;
    Unit* worm = GetWormRedirectTarget(botAI, holder);
    return worm && !IsWormSubmerged(worm) ? worm : nullptr;
}

bool NorthrendWormsRepositionAction::Execute(Event /*event*/)
{
    WormMovePlan plan;
    if (!GetWormMovePlan(botAI, plan) || plan.reason == WormMoveReason::None)
        return false;

    if (!botAI->CanMove())
        return false;

    LastMovement& last = AI_VALUE(LastMovement&, "last movement");
    Position spot;
    WormMoveReason reason = plan.reason;
    WormSpotTier tier = WormSpotTier::Full;
    if (plan.held)
    {
        uint32 const age = getMSTimeDiff(plan.hold.issuedMs, getMSTime());
        if (BookedOn(last, plan.hold.spot) && age < WORM_WALK_LATCH_MS && (bot->isMoving() || age < WALK_STALL_MS))
            return true;

        spot = plan.hold.spot;
        reason = plan.hold.reason;
        tier = plan.hold.tier;
    }

    bool const pinned = bot->IsMovementPreventedByCasting();
    if (pinned && !plan.urgent)
        return false;

    if (!plan.held && !FindWormSpot(bot, plan, spot, tier))
    {
        if (plan.urgent)
            return true;

        BackOffWormSearch(botAI);
        return false;
    }

    if (pinned)
        bot->InterruptNonMeleeSpells(true);

    if ((_hasIssuedSpot && BookedOn(last, _issuedSpot)) || (plan.held && BookedOn(last, plan.hold.spot)))
        last.clear();

    DropForeignBooking(last, spot, MovementPriority::MOVEMENT_COMBAT);

    MovementPriority const priority =
        plan.urgent || IsWormCureReason(reason) ? MovementPriority::MOVEMENT_FORCED : MovementPriority::MOVEMENT_COMBAT;
    float const travel = bot->GetExactDist2d(spot);
    switch (TryMoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false,
                      false, true, priority, true))
    {
        case MoveOutcome::Issued:
            SetWormHold(botAI, spot, reason, tier, false);
            _issuedSpot = spot;
            _hasIssuedSpot = true;
            if (IsWormCureReason(reason) && travel > WORM_CURE_NITRO_FROM)
                UseNitroBoosts(bot);

            return true;
        case MoveOutcome::AlreadyThere:
            if (WormHoldParks(reason, tier))
                SetWormHold(botAI, spot, reason, tier, true);

            return false;
        default:
            return plan.urgent;
    }
}

bool NorthrendWormsLeavePoolAction::Execute(Event /*event*/)
{
    if (!InSlimePoolWithoutWorms(botAI))
    {
        _hasExit = false;
        return false;
    }

    if (!botAI->CanMove())
        return false;

    LastMovement& last = AI_VALUE(LastMovement&, "last movement");
    uint32 const now = getMSTime();
    if (_hasExit)
    {
        uint32 const age = getMSTimeDiff(_exitMs, now);
        bool const exitClear = ClearOfCircles(GetSlimePoolCircles(botAI, 0, WORM_POOL_TRIGGER_PAD), _exitSpot);
        if (exitClear && BookedOn(last, _exitSpot) && age < WORM_WALK_LATCH_MS &&
            (bot->isMoving() || age < WALK_STALL_MS))
            return true;

        if (BookedOn(last, _exitSpot))
            last.clear();

        _hasExit = false;
    }

    Position spot;
    if (!FindSlimePoolExit(botAI, spot))
        return false;

    if (bot->IsMovementPreventedByCasting())
        bot->InterruptNonMeleeSpells(true);

    DropForeignBooking(last, spot, MovementPriority::MOVEMENT_COMBAT);
    switch (TryMoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false,
                      false, true, MovementPriority::MOVEMENT_FORCED, true))
    {
        case MoveOutcome::Issued:
            _exitSpot = spot;
            _exitMs = now;
            _hasExit = true;
            return true;
        case MoveOutcome::AlreadyThere:
            return false;
        default:
            return true;
    }
}

bool NorthrendWormsHealToxinCarrierAction::Execute(Event /*event*/)
{
    Player* carrier = GetWormToxinHealTarget(botAI);
    return carrier && CastRaidThroughputHeal(botAI, carrier);
}

bool NorthrendWormsPurgeToxinAction::Execute(Event /*event*/)
{
    char const* purge = GetWormToxinSelfPurge(botAI);
    return purge && botAI->CastSpell(purge, bot);
}
