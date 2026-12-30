/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPActions.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "SWPEncounter_Felmyst.h"
#include "SWPShared.h"

using namespace SwpHelpers;
using namespace EncounterHelpers;

bool FelmystTanksPositionBossOnGroundAction::Execute(Event /*event*/)
{
    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    if (!felmyst)
        return false;

    if (AI_VALUE(Unit*, "current target") != felmyst)
        return Attack(felmyst);

    constexpr float stopForHealHealthPct = 50.0f;
    if (felmyst->GetVictim() != bot || bot->GetHealthPct() < stopForHealHealthPct ||
        !bot->IsWithinMeleeRange(felmyst))
    {
        return false;
    }

    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetTankPathStep(
            bot, GetFelmystActiveTankGroundPosition(*felmyst), SWP_ARRIVAL_DISTANCE, felmyst,
            moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false, priority,
        true, backwards);
}

bool FelmystRangedStackInThreeGroupsAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    if (!felmyst)
        return false;

    Position position;
    if (!TryGetFelmystRangedPosition(bot, felmyst, position))
        return false;

    float moveX;
    float moveY;
    if (!GetPathStepTowardPoint(
            bot, position, SWP_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, moveX, moveY))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

bool FelmystMeleeStackBehindBossAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    if (!felmyst)
        return false;

    Position const position =
        GetFelmystGroundStackPosition(bot, *felmyst, FelmystGroundStack::Back);

    float moveX;
    float moveY;
    if (!GetPathStepTowardPoint(
            bot, position, FELMYST_MELEE_STACK_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, moveX, moveY))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

bool FelmystRunAwayFromEncapsulatedPlayerAction::Execute(Event /*event*/)
{
    Player* encapsulateTarget = GetFelmystEncapsulateTarget(bot);
    if (!encapsulateTarget || encapsulateTarget == bot)
        return false;

    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    if (!felmyst)
        return false;

    FelmystGroundStack const targetStack = GetClosestFelmystGroundStack(
        bot, felmyst, encapsulateTarget);

    if (targetStack == FelmystGroundStack::None ||
        bot->GetExactDist2d(encapsulateTarget) >= ENCAPSULATE_CLEARANCE)
    {
        return false;
    }

    auto const tryMoveToStack = [&](FelmystGroundStack stack)
    {
        Position const position = GetFelmystGroundStackPosition(bot, *felmyst, stack);
        if (encapsulateTarget->GetExactDist2d(position) < ENCAPSULATE_CLEARANCE)
            return false;

        float moveX;
        float moveY;
        if (!GetPathStepTowardPoint(
                bot, position, SWP_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, moveX, moveY))
        {
            return false;
        }

        return MoveTo(
            MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false);
    };

    FelmystGroundStack first = FelmystGroundStack::Back;
    FelmystGroundStack second = targetStack == FelmystGroundStack::Left ?
        FelmystGroundStack::Right : FelmystGroundStack::Left;
    if (targetStack == FelmystGroundStack::Back)
    {
        Position const left =
            GetFelmystGroundStackPosition(bot, *felmyst, FelmystGroundStack::Left);
        Position const right =
            GetFelmystGroundStackPosition(bot, *felmyst, FelmystGroundStack::Right);
        bool const leftIsNearer = bot->GetExactDist2d(left) <= bot->GetExactDist2d(right);
        first = leftIsNearer ? FelmystGroundStack::Left : FelmystGroundStack::Right;
        second = leftIsNearer ? FelmystGroundStack::Right : FelmystGroundStack::Left;
    }

    return tryMoveToStack(first) || tryMoveToStack(second);
}

bool FelmystMassDispelGasNovaAction::Execute(Event /*event*/)
{
    uint32 const spellId = Id(SwpSpells::SPELL_MASS_DISPEL);
    Player* gasNovaTarget = GetFelmystGasNovaDispelTarget(bot);
    if (!gasNovaTarget || !IsInSpellReach(bot, gasNovaTarget, spellId))
        return false;

    return botAI->CanCastSpell(spellId, gasNovaTarget) && botAI->CastSpell(spellId, gasNovaTarget);
}

bool FelmystMoveIntoMassDispelReachAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Player* gasNovaTarget = GetFelmystGasNovaDispelTarget(bot);
    if (!gasNovaTarget || IsInSpellReach(bot, gasNovaTarget, Id(SwpSpells::SPELL_MASS_DISPEL)))
        return false;

    constexpr float stopDistance = MASS_DISPEL_REACH - 1.0f;

    float moveX;
    float moveY;
    if (!GetPathStepTowardUnit(bot, gasNovaTarget, stopDistance, PATH_STEP_DISTANCE, moveX, moveY))
        return false;

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

bool FelmystMoveIntoMassDispelReachAction::isUseful()
{
    return IsFelmystMassDispelReady(bot);
}

bool FelmystMoveToAirGroupPositionAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    Position position;
    if (!TryGetFelmystAirGroupPosition(felmyst, position) ||
        bot->GetExactDist2d(position) <= FELMYST_GROUP_ARRIVAL_DISTANCE)
    {
        return false;
    }

    // The bot waits rather than cross a vapor trail, or the beam chasing another player, to reach
    // its position because trails are gone within 20s, and vapor avoidance keeps it clear.
    float stepX;
    float stepY;
    if (TryGetFelmystAirStep(
            bot, position, GetDemonicVaporHazards(bot), DEMONIC_VAPOR_CLEARANCE, FogLane::None,
            stepX, stepY) != FelmystAirStep::Step)
    {
        return false;
    }

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_THE_SUNWELL, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

bool FelmystAvoidDemonicVaporAction::Execute(Event /*event*/)
{
    if (IsLastStepInProgress(bot, _lastStepMs))
        return false;

    Position destination;
    if (!TryGetFelmystVaporAvoidancePosition(bot, GetDemonicVaporHazards(bot), destination))
        return false;

    float stepX;
    float stepY;
    bool backwards;
    if (!GetStepToPosition(bot, destination, 0.0f, nullptr, stepX, stepY, backwards))
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    if (!MoveTo(
            MAP_THE_SUNWELL, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false))
    {
        return false;
    }

    _lastStepMs = getMSTime();
    return true;
}

bool FelmystAvoidDemonicVaporAction::isUseful()
{
    return IsNearFelmystDemonicVaporHazard(bot);
}

bool FelmystKiteDemonicVaporAction::Execute(Event /*event*/)
{
    Creature* demonicVapor = GetFelmystOwnDemonicVapor(bot);
    if (!demonicVapor)
        return false;

    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    if (!felmyst)
        return false;

    if (demonicVapor->GetGUID() != _demonicVaporGuid)
        StartRoute(felmyst, demonicVapor->GetGUID());

    if (IsLastStepInProgress(bot, _lastStepMs))
        return false;

    if (_throughPosition &&
        bot->GetExactDist2d(*_throughPosition) <= FELMYST_GROUP_ARRIVAL_DISTANCE)
    {
        _throughPosition = nullptr;
    }

    while (!_throughPosition && _routePointIndex + 1 < _route->size() &&
        bot->GetExactDist2d((*_route)[_routePointIndex]) <= FELMYST_ROUTE_POINT_ARRIVAL_DISTANCE)
    {
        ++_routePointIndex;
    }

    Position const& target = _throughPosition ? *_throughPosition : (*_route)[_routePointIndex];

    // No detours for trails, beams, or the crate: the route already keeps clear of all three.
    float stepX;
    float stepY;
    bool backwards;
    if (!GetStepToPosition(
            bot, target, FELMYST_ROUTE_POINT_ARRIVAL_DISTANCE, nullptr, stepX, stepY, backwards))
    {
        return false;
    }

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    if (!MoveTo(
            MAP_THE_SUNWELL, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false))
    {
        return false;
    }

    _lastStepMs = getMSTime();
    return true;
}

// The route depends on whether this is the first or second beam of the air phase.
void FelmystKiteDemonicVaporAction::StartRoute(Unit* felmyst, ObjectGuid const& demonicVaporGuid)
{
    FelmystEncounterState const* state = FindFelmystState(bot->GetInstanceId());
    FelmystAirEnd end = state ? state->airPhaseEnd : FelmystAirEnd::None;
    if (end == FelmystAirEnd::None)
        end = GetNearestFelmystAirEnd(felmyst);

    uint8 const demonicVaporCount = state ? state->demonicVaporCount : 0;

    _demonicVaporGuid = demonicVaporGuid;
    _route = &GetFelmystDemonicVaporRoute(end, demonicVaporCount);
    _routePointIndex = 0;
    _lastStepMs.reset();
    _throughPosition = demonicVaporCount == 2 &&
        state->firstDemonicVaporTargetGuid == bot->GetGUID() ?
        &GetFelmystGroupPosition(end, 1) : nullptr;
}

bool FelmystCcUnyieldingDeadAction::Execute(Event /*event*/)
{
    std::string const spell = bot->getClass() == CLASS_MAGE ? "frost nova" : "frost trap";
    return botAI->CanCastSpell(spell, bot) && botAI->CastSpell(spell, bot);
}

bool FelmystCcUnyieldingDeadAction::isUseful()
{
    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_MAGE && botClass != CLASS_HUNTER)
        return false;

    for (ObjectGuid const& guid : context->GetValue<GuidVector>("attackers")->RefGet())
    {
        if (guid.GetEntry() != Id(SwpNpcs::NPC_UNYIELDING_DEAD))
            continue;

        Unit* unyieldingDead = botAI->GetUnit(guid);
        if (unyieldingDead && unyieldingDead->IsAlive() &&
            bot->GetExactDist(unyieldingDead) <= FELMYST_UNYIELDING_DEAD_CC_RADIUS)
        {
            return true;
        }
    }

    return false;
}

bool FelmystMoveToSafeFogLaneAction::Execute(Event /*event*/)
{
    if (IsLastStepInProgress(bot, _lastStepMs))
        return false;

    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    if (!felmyst)
        return false;

    FogLane const fogLane = GetFelmystFogLaneToClear(bot, felmyst);
    FogLane const thirdBreathLane =
        fogLane == FogLane::None ? GetFelmystPostThirdBreathLane(felmyst) : FogLane::None;
    if (fogLane == FogLane::None && thirdBreathLane == FogLane::None)
        return false;

    // After the third breath, the move to her landing never enters the last lane's lingering fog.
    Position destination;
    if (thirdBreathLane != FogLane::None)
    {
        if (!TryGetFelmystLandingApproachDestination(bot, thirdBreathLane, felmyst, destination))
            return false;
    }
    else
    {
        destination = GetFelmystFogStopPosition(bot, fogLane);
    }

    // If every heading runs over a trail, cross one anyway because getting charmed by the fog is
    // much worse than taking damage and spawning skeletons from the trail.
    float stepX;
    float stepY;
    if (TryGetFelmystAirStep(
            bot, destination, GetDemonicVaporHazards(bot), FOG_MOVE_VAPOR_CLEARANCE,
            thirdBreathLane, stepX, stepY) == FelmystAirStep::Blocked)
    {
        return false;
    }

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    if (!MoveTo(
            MAP_THE_SUNWELL, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false))
    {
        return false;
    }

    _lastStepMs = getMSTime();
    return true;
}

bool FelmystMeleeClearTargetAction::Execute(Event /*event*/)
{
    StandDown(botAI);
    CallBackPets(bot);
    return true;
}

bool FelmystKillCharmedPlayerAction::Execute(Event /*event*/)
{
    Player* charmedPlayer = GetFelmystCharmedTarget(botAI);
    if (!charmedPlayer)
        return false;

    return AI_VALUE(Unit*, "current target") != charmedPlayer && Attack(charmedPlayer);
}

bool FelmystManageLandingDpsTimerAction::Execute(Event /*event*/)
{
    Unit* felmyst = GetSwpBoss(bot, SwpBosses::DATA_FELMYST);
    if (!felmyst)
        return false;

    FelmystEncounterState& state = FelmystState(felmyst->GetInstanceId());

    auto const clearTimers = [&state]
    {
        if (!state.landingDpsWaitStartMs && !state.landingTouchdownMs)
            return false;

        state.landingDpsWaitStartMs.reset();
        state.landingTouchdownMs.reset();
        return true;
    };

    if (felmyst->IsFlying())
    {
        // At the pull, Felmyst lands on the pulling player, so the landing points used after each
        // air phase don't apply. Until her first takeoff, any flight counts as landing instead.
        if (state.takeoffMs && !IsFelmystLanding(felmyst))
            return clearTimers();

        if (state.landingDpsWaitStartMs)
            return false;

        state.landingDpsWaitStartMs = getMSTime();
        state.landingTouchdownMs.reset();
        return true;
    }

    if (!state.landingDpsWaitStartMs)
        return false;

    if (!state.landingTouchdownMs)
    {
        state.landingTouchdownMs = getMSTime();
        return true;
    }

    if (GetMSTimeDiffToNow(*state.landingTouchdownMs) < FELMYST_GROUNDED_DPS_WAIT_MS)
        return false;

    return clearTimers();
}

bool FelmystStopAttackingForLandingAction::Execute(Event /*event*/)
{
    return StopAttackingAndChanneling(bot);
}

bool FelmystSelectTargetForHoldAction::Execute(Event /*event*/)
{
    if (PlayerbotAI::IsTank(bot))
        return SelectTarget(botAI, AI_VALUE(Unit*, "tank target"));

    return SelectTarget(botAI, AI_VALUE(Unit*, "dps target"));
}

bool FelmystSelectTargetForHoldAction::isUseful()
{
    return botAI->GetState() == BOT_STATE_NON_COMBAT;
}

bool FelmystSetPetStanceAction::Execute(Event /*event*/)
{
    return SetMinionStancesForHold(bot, IsFelmystPetHoldActive(bot), _previousReactStates);
}

bool FelmystSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}
