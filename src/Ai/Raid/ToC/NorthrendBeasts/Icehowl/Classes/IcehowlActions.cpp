/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IcehowlActions.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "IcehowlBreath.h"
#include "IcehowlCharge.h"
#include "JormungarsPools.h"
#include "LastMovementValue.h"
#include "NorthrendBeastsState.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "Timer.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCNorthrendBeasts;
using namespace EncounterHelpers;

namespace
{
constexpr float DODGE_ARRIVE = 1.0f;
constexpr uint32 DODGE_LATCH_MS = 5000;
constexpr uint32 DODGE_STALL_MS = 500;
constexpr float DODGE_SPOT_TOLERANCE = 0.5f;
constexpr uint32 DAZE_NITRO_RETRY_MS = 15000;
}

bool IcehowlTankHoldBossAction::Execute(Event /*event*/)
{
    Unit* icehowl = GetEngagedBeast(botAI, NorthrendBeast::Icehowl);
    if (!icehowl)
        return false;

    Creature* creature = icehowl->ToCreature();
    bool const passive = creature && creature->GetReactState() == REACT_PASSIVE;
    Unit* victim = icehowl->GetVictim();
    Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
    bool const victimIsTank = victimPlayer && IsBeastsTank(victimPlayer);
    if (!passive && !victimIsTank && CastClassTaunt(botAI, icehowl))
        return true;

    if (AI_VALUE(Unit*, "current target") != icehowl)
        return Attack(icehowl);

    return false;
}

bool IcehowlClearChargePathAction::Execute(Event /*event*/)
{
    Position start;
    Position end;
    if (!IcehowlChargeLatched(botAI, start, end))
    {
        _hasDodgeSpot = false;
        return false;
    }

    if (!botAI->CanMove())
        return false;

    float const fromLane = DistanceToIcehowlLane(start, end, bot->GetPositionX(), bot->GetPositionY());
    bool const inLane = fromLane < ICEHOWL_TRAMPLE_RADIUS;
    uint32 const now = getMSTime();

    bool replacing = false;
    if (_hasDodgeSpot)
    {
        uint32 const age = getMSTimeDiff(_dodgeSpotMs, now);
        bool const spotClear = DistanceToIcehowlLane(start, end, _dodgeSpot.GetPositionX(),
                                                     _dodgeSpot.GetPositionY()) >= ICEHOWL_CHARGE_TIGHT_CLEARANCE;
        if (age < DODGE_LATCH_MS && spotClear)
        {
            if (bot->GetExactDist2d(_dodgeSpot.GetPositionX(), _dodgeSpot.GetPositionY()) <= DODGE_ARRIVE)
                return false;

            LastMovement& last = AI_VALUE(LastMovement&, "last movement");
            bool const bookedHere = std::fabs(last.lastMoveShort.GetPositionX() - _dodgeSpot.GetPositionX()) <= DODGE_SPOT_TOLERANCE &&
                                    std::fabs(last.lastMoveShort.GetPositionY() - _dodgeSpot.GetPositionY()) <= DODGE_SPOT_TOLERANCE;
            if (!_dodgeParked && bookedHere && !bot->IsMovementPreventedByCasting() &&
                (bot->isMoving() || age < DODGE_STALL_MS))
                return true;
        }

        replacing = !_dodgeParked;
        _hasDodgeSpot = false;
    }

    HazardSweepCache sweep;
    std::vector<HazardCircle> const pools = GetSlimePoolCircles(botAI, WORM_POOL_SOON_TICKS, WORM_POOL_CLEARANCE_PAD);
    Position spot = FindLaneClearSpot(bot, start, end, ICEHOWL_CHARGE_CLEARANCE, pools, &sweep);
    if (spot == Position())
    {
        if (fromLane >= ICEHOWL_CHARGE_TIGHT_CLEARANCE && !InAnyCircle(pools, bot->GetPosition()))
        {
            _dodgeSpot = bot->GetPosition();
            _dodgeSpotMs = now;
            _hasDodgeSpot = true;
            _dodgeParked = true;
            return false;
        }

        spot = FindLaneClearSpot(bot, start, end, ICEHOWL_CHARGE_TIGHT_CLEARANCE, pools, &sweep);
        if (spot == Position() && !pools.empty())
            spot = FindLaneClearSpot(bot, start, end, ICEHOWL_CHARGE_TIGHT_CLEARANCE, {}, &sweep);
    }

    if (spot == Position())
        return inLane;

    if (bot->IsMovementPreventedByCasting())
        bot->InterruptNonMeleeSpells(true);

    switch (IssueDodge(spot, replacing))
    {
        case MoveOutcome::Issued:
            break;
        case MoveOutcome::AlreadyThere:
            return false;
        default:
            return inLane;
    }

    _dodgeSpot = spot;
    _dodgeSpotMs = now;
    _hasDodgeSpot = true;
    _dodgeParked = false;
    return true;
}

MoveOutcome IcehowlClearChargePathAction::IssueDodge(Position const& spot, bool replacing)
{
    if (replacing)
        AI_VALUE(LastMovement&, "last movement").clear();

    auto const issue = [this, &spot]()
    {
        return TryMoveTo(bot->GetMapId(), spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false,
                         false, false, true, MovementPriority::MOVEMENT_FORCED, true);
    };

    MoveOutcome const outcome = issue();
    if (outcome != MoveOutcome::Duplicate && outcome != MoveOutcome::Waiting)
        return outcome;

    if (bot->isMoving())
        return outcome == MoveOutcome::Duplicate ? MoveOutcome::Issued : outcome;

    AI_VALUE(LastMovement&, "last movement").clear();
    return issue();
}

bool IcehowlTankDefensiveAction::Execute(Event /*event*/)
{
    uint32 const defensive = NextTankDefensive(botAI, bot);
    return defensive && botAI->CastSpell(defensive, bot);
}

bool IcehowlMoveToBreathStandAction::Execute(Event /*event*/)
{
    IcehowlBreathStand stand;
    if (!GetIcehowlBreathStand(botAI, stand) ||
        IsOnIcehowlBreathStand(stand, bot->GetPositionX(), bot->GetPositionY(), ICEHOWL_SPREAD_ARRIVE_DEG,
                               stand.arrive))
    {
        DropWalk();
        return false;
    }

    if (Position const* spot = WalkInFlight())
        if (IsOnIcehowlBreathStand(stand, spot->GetPositionX(), spot->GetPositionY(), ICEHOWL_SPREAD_TRIGGER_DEG,
                                   stand.trigger))
            return true;

    return WalkTo(stand.spot);
}

bool IcehowlDazeNitroAction::isUseful()
{
    return !_tried || getMSTimeDiff(_triedMs, getMSTime()) >= DAZE_NITRO_RETRY_MS;
}

bool IcehowlDazeNitroAction::Execute(Event /*event*/)
{
    _tried = true;
    _triedMs = getMSTime();

    return GetEngagedBeast(botAI, NorthrendBeast::Icehowl) && UseNitroBoosts(bot);
}
