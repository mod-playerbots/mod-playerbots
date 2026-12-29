/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPActions.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "SWPEncounter_Brut.h"
#include "SWPShared.h"

using namespace SwpHelpers;
using namespace EncounterHelpers;

bool BrutallusTanksPositionAndSwapAction::Execute(Event event)
{
    Unit* brutallus = GetSwpBoss(bot, SwpBosses::DATA_BRUTALLUS);
    if (!brutallus)
        return false;

    if (AI_VALUE(Unit*, "current target") != brutallus)
        return Attack(brutallus);

    Player* mainTank = GetGroupMainTank(bot);
    Player* assistTank = GetGroupAssistTank(bot, 0);

    // Without two living tanks, just bail and fall back to standard tank logic. You're screwed
    // anyway unless Brutallus is almost dead.
    if (!mainTank || !assistTank)
        return false;

    uint32 const mainTankStacks = mainTank->GetAuraCount(Id(SwpSpells::SPELL_METEOR_SLASH));
    uint32 const assistTankStacks = assistTank->GetAuraCount(Id(SwpSpells::SPELL_METEOR_SLASH));

    if (mainTank == bot)
    {
        if (brutallus->GetVictim() != bot && !mainTankStacks &&
            (!assistTankStacks || assistTankStacks >= BRUTALLUS_METEOR_SLASH_SWAP_STACKS))
        {
            return botAI->DoSpecificAction("taunt spell", event, true);
        }

        if (_mainTankInPlace || brutallus->GetVictim() != bot)
            return false;

        uint32 const now = getMSTime();
        if (!_placementStartMs)
            _placementStartMs = now;

        if (IsBrutallusMainTankInPlace(bot, *brutallus) ||
            getMSTimeDiff(*_placementStartMs, now) >= BRUTALLUS_PLACEMENT_TIMEOUT_MS)
        {
            _mainTankInPlace = true;
            return false;
        }

        constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
        if (IsWaitingForLastMove(priority))
            return false;

        // Brutallus keeps running at a victim that moves before he has stopped.
        if (brutallus->isMoving())
            return false;

        Position const destination = GetBrutallusMainTankDestination(bot, *brutallus);

        float moveX;
        float moveY;
        float moveZ;
        bool backwards;
        if (!GetBrutallusMainTankStep(bot, *brutallus, destination, moveX, moveY, moveZ, backwards))
            return false;

        if (backwards && !bot->IsWithinMeleeRange(brutallus))
            return false;

        return MoveTo(
            MAP_THE_SUNWELL, moveX, moveY, moveZ, false, false, false, false, priority, true,
            backwards);
    }

    if (assistTank == bot)
    {
        if (brutallus->GetVictim() != bot && !assistTankStacks &&
            mainTankStacks >= BRUTALLUS_METEOR_SLASH_SWAP_STACKS)
        {
            return botAI->DoSpecificAction("taunt spell", event, true);
        }

        constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
        if (IsWaitingForLastMove(priority))
            return false;

        float const mainTankAngle = GetBrutallusMainTankAngle(*brutallus, mainTank);
        Position const position = GetBrutallusPositionAtAngle(
            bot, *brutallus, mainTankAngle + BRUTALLUS_ASSIST_TANK_ANGLE_OFFSET,
            BRUTALLUS_TANK_POSITION_RADIUS);

        float moveX;
        float moveY;
        bool backwards;
        if (!GetTankPathStep(
                bot, position, BRUTALLUS_ARRIVAL_DISTANCE, brutallus, moveX, moveY, backwards))
        {
            return false;
        }

        return MoveTo(
            MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
            priority, true, backwards);
    }

    return false;
}

bool BrutallusPositionMeleeAtRearCenterAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* brutallus = GetSwpBoss(bot, SwpBosses::DATA_BRUTALLUS);
    if (!brutallus)
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    Player* assistTank = GetGroupAssistTank(bot, 0);

    uint8 meleeIndex = 0;
    if (!TryGetBrutallusAssignedPositionIndex(bot, meleeIndex))
        return false;

    Position const position =
        GetBrutallusMeleePosition(bot, *brutallus, mainTank, assistTank, meleeIndex);

    float moveX;
    float moveY;
    if (!GetPathStepTowardPoint(
            bot, position, BRUTALLUS_MELEE_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, moveX, moveY))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

bool BrutallusPositionRangedInTwoGroupsAction::Execute(Event /*event*/)
{
    Unit* brutallus = GetSwpBoss(bot, SwpBosses::DATA_BRUTALLUS);
    if (!brutallus)
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    Player* assistTank = GetGroupAssistTank(bot, 0);

    ObjectGuid const guid = bot->GetGUID();
    uint8 rangedIndex = 0;
    if (!TryGetBrutallusAssignedPositionIndex(bot, rangedIndex))
        return false;

    BrutallusEncounterState& state = BrutallusState(bot->GetInstanceId());
    auto& burnStates = state.rangedBurnStates;
    BrutallusRangedBurnState burnState = GetBrutallusBurnState(state, guid);

    if (burnState == BrutallusRangedBurnState::MovingToInnerLane)
    {
        ReleaseBrutallusBurnPad(bot);
        burnStates.erase(guid);
        burnState = BrutallusRangedBurnState::None;
    }
    else if (burnState == BrutallusRangedBurnState::TraversingInnerLane ||
        burnState == BrutallusRangedBurnState::MovingToBurnPosition ||
        burnState == BrutallusRangedBurnState::AtBurnPosition)
    {
        burnState = BrutallusRangedBurnState::MovingToOuterLane;
        burnStates[guid] = burnState;
    }

    if (burnState == BrutallusRangedBurnState::MovingToOuterLane)
    {
        Position const position = GetBrutallusPositionAtAngle(
            bot, *brutallus, brutallus->GetAbsoluteAngle(bot), BRUTALLUS_OUTER_LANE_RADIUS);

        if (bot->GetExactDist2d(position) <= BRUTALLUS_ARRIVAL_DISTANCE)
        {
            burnStates[guid] = BrutallusRangedBurnState::TraversingOuterLane;
            return false;
        }

        return StepToPosition(position);
    }

    if (burnState == BrutallusRangedBurnState::TraversingOuterLane)
    {
        Position const returnTargetPosition = GetBrutallusRangedPosition(
            bot, *brutallus, mainTank, assistTank, rangedIndex, BRUTALLUS_OUTER_LANE_RADIUS);
        Position const position = GetBrutallusLaneStep(
            bot, *brutallus, returnTargetPosition, BRUTALLUS_OUTER_LANE_RADIUS);

        if (bot->GetExactDist2d(returnTargetPosition) <= BRUTALLUS_ARRIVAL_DISTANCE)
            burnStates[guid] = BrutallusRangedBurnState::ReturningToNormalPosition;

        if (bot->GetExactDist2d(position) <= BRUTALLUS_ARRIVAL_DISTANCE)
            return false;

        return MoveTo(
            MAP_THE_SUNWELL, position.GetPositionX(), position.GetPositionY(),
            position.GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_COMBAT,
            true, false);
    }

    if (burnState == BrutallusRangedBurnState::ReturningToNormalPosition)
    {
        Position const position = GetBrutallusRangedPosition(
            bot, *brutallus, mainTank, assistTank, rangedIndex, BRUTALLUS_NORMAL_RANGED_RADIUS);

        if (bot->GetExactDist2d(position) <= BRUTALLUS_ARRIVAL_DISTANCE)
        {
            ReleaseBrutallusBurnPad(bot);
            burnStates.erase(guid);
            return false;
        }

        return StepToPosition(position);
    }

    return StepToPosition(GetBrutallusRangedPosition(
        bot, *brutallus, mainTank, assistTank, rangedIndex, BRUTALLUS_NORMAL_RANGED_RADIUS));
}

bool BrutallusPositionRangedInTwoGroupsAction::StepToPosition(Position const& position)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    float moveX;
    float moveY;
    if (!GetPathStepTowardPoint(
            bot, position, BRUTALLUS_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, moveX, moveY))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

bool BrutallusIsolateBurnAction::Execute(Event /*event*/)
{
    Unit* brutallus = GetSwpBoss(bot, SwpBosses::DATA_BRUTALLUS);
    if (!brutallus)
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    Player* assistTank = GetGroupAssistTank(bot, 0);

    ObjectGuid const guid = bot->GetGUID();
    uint8 rangedIndex = 0;
    if (!TryGetBrutallusAssignedPositionIndex(bot, rangedIndex))
        return false;

    BrutallusEncounterState& state = BrutallusState(bot->GetInstanceId());
    auto& burnStates = state.rangedBurnStates;
    BrutallusRangedBurnState burnState = GetBrutallusBurnState(state, guid);

    if (burnState == BrutallusRangedBurnState::None ||
        burnState == BrutallusRangedBurnState::MovingToOuterLane ||
        burnState == BrutallusRangedBurnState::TraversingOuterLane ||
        burnState == BrutallusRangedBurnState::ReturningToNormalPosition)
    {
        burnState = BrutallusRangedBurnState::MovingToInnerLane;
        burnStates[guid] = burnState;
    }

    if (burnState == BrutallusRangedBurnState::MovingToInnerLane)
    {
        Position const position = GetBrutallusRangedPosition(
            bot, *brutallus, mainTank, assistTank, rangedIndex, BRUTALLUS_INNER_LANE_RADIUS);

        if (bot->GetExactDist2d(position) <= BRUTALLUS_ARRIVAL_DISTANCE)
        {
            burnStates[guid] = BrutallusRangedBurnState::TraversingInnerLane;
            return false;
        }

        return StepToPosition(position);
    }

    if (burnState == BrutallusRangedBurnState::TraversingInnerLane)
    {
        Position padIngressPosition;
        if (!TryGetBrutallusBurnPadPosition(
                bot, *brutallus, mainTank, rangedIndex,
                BRUTALLUS_INNER_LANE_RADIUS, padIngressPosition))
        {
            return false;
        }

        Position const position = GetBrutallusLaneStep(
            bot, *brutallus, padIngressPosition, BRUTALLUS_INNER_LANE_RADIUS);

        if (bot->GetExactDist2d(padIngressPosition) <= BRUTALLUS_ARRIVAL_DISTANCE)
            burnStates[guid] = BrutallusRangedBurnState::MovingToBurnPosition;

        if (bot->GetExactDist2d(position) <= BRUTALLUS_ARRIVAL_DISTANCE)
            return false;

        return MoveTo(
            MAP_THE_SUNWELL, position.GetPositionX(), position.GetPositionY(),
            position.GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_COMBAT,
            true, false);
    }

    Position position;
    if (!TryGetBrutallusBurnPadPosition(
            bot, *brutallus, mainTank, rangedIndex, BRUTALLUS_BURN_PAD_RADIUS, position))
    {
        return false;
    }

    if (bot->GetExactDist2d(position) <= BRUTALLUS_ARRIVAL_DISTANCE)
    {
        burnStates[guid] = BrutallusRangedBurnState::AtBurnPosition;
        return false;
    }

    return StepToPosition(position);
}

bool BrutallusIsolateBurnAction::isUseful()
{
    return !PlayerbotAI::IsMelee(bot);
}

bool BrutallusIsolateBurnAction::StepToPosition(Position const& position)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    float moveX;
    float moveY;
    if (!GetPathStepTowardPoint(
            bot, position, BRUTALLUS_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, moveX, moveY))
    {
        return false;
    }

    return MoveTo(
        MAP_THE_SUNWELL, moveX, moveY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}
