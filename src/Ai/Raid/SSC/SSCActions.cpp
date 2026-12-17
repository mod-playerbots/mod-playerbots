/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SSCActions.h"
#include "EncounterHelpers.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include "SSCHelpers.h"
#include "ThreatHelpers.h"
#include <algorithm>
#include <cmath>

using namespace SscHelpers;
using namespace EncounterHelpers;

// Shared

bool SscResetEncounterStatesAction::Execute(Event /*event*/)
{
    bool reset = false;

    Action* vashjSpreadAction = context->GetAction("lady vashj phase 1 spread ranged in arc");
    if (vashjSpreadAction && static_cast<LadyVashjPhase1SpreadRangedInArcAction*>(
            vashjSpreadAction)->ResetRangedPosition())
    {
        reset = true;
    }

    Action* lurkerSpreadAction = context->GetAction("the lurker below spread ranged in arc");
    if (lurkerSpreadAction && static_cast<TheLurkerBelowSpreadRangedInArcAction*>(
            lurkerSpreadAction)->ResetRangedPosition())
    {
        reset = true;
    }

    Action* hydrossPetAction = context->GetAction("hydross the unstable set pet stance");
    if (hydrossPetAction &&
        static_cast<HydrossTheUnstableSetPetStanceAction*>(hydrossPetAction)->ResetPetStance())
    {
        reset = true;
    }

    Action* leotherasPetAction = context->GetAction("leotheras the blind set pet stance");
    if (leotherasPetAction &&
        static_cast<LeotherasTheBlindSetPetStanceAction*>(leotherasPetAction)->ResetPetStance())
    {
        reset = true;
    }

    Action* karathressPetAction = context->GetAction("fathom-lord karathress set pet stance");
    if (karathressPetAction &&
        static_cast<FathomLordKarathressSetPetStanceAction*>(karathressPetAction)->ResetPetStance())
    {
        reset = true;
    }

    Action* vashjPetAction = context->GetAction("lady vashj set pet stance");
    if (vashjPetAction &&
        static_cast<LadyVashjSetPetStanceAction*>(vashjPetAction)->ResetPetStance())
    {
        reset = true;
    }

    for (char const* name :
        { "lady vashj avoid toxic spores", "lady vashj melee move around toxic spores" })
    {
        Action* sporeAction = context->GetAction(name);
        if (sporeAction && static_cast<LadyVashjAvoidToxicSporesAction*>(
                sporeAction)->ResetBreakoutPosition())
        {
            reset = true;
        }
    }

    if (!IsMechanicTrackerBot(bot, SSC_MAP_ID))
        return reset;

    reset |= SscResetInstance(bot->GetInstanceId());
    reset |= ClearStrategyTargetIcon(bot, RtiTargetValue::skullIndex, {
        Id(SscNpcs::NPC_FATHOM_GUARD_TIDALVESS),
        Id(SscNpcs::NPC_FATHOM_GUARD_SHARKKIS),
        Id(SscNpcs::NPC_FATHOM_LORD_KARATHRESS),
    });
    reset |= ClearStrategyTargetIcon(
        bot, RtiTargetValue::crossIndex, { Id(SscNpcs::NPC_FATHOM_GUARD_CARIBDIS) });

    return reset;
}

bool SscAssignClassRolesAction::Execute(Event /*event*/)
{
    return UpdateSscClassRoles(botAI);
}

bool SscMisdirectToMainTankAction::Execute(Event /*event*/)
{
    Unit* boss = GetSscBoss(bot, _boss);
    if (!boss)
        return false;

    Player* tank = GetGroupMainTank(bot);
    if (!tank || !tank->IsAlive())
        return false;

    return MisdirectToTank(botAI, boss, tank);
}

bool SscStopAttackingAction::Execute(Event /*event*/)
{
    return StopAttackingAndChanneling(bot);
}

bool SscSelectTargetForHoldAction::Execute(Event /*event*/)
{
    return SelectTarget(botAI, AI_VALUE(Unit*, "dps target"));
}

bool SscSelectTargetForHoldAction::isUseful()
{
    return botAI->GetState() == BOT_STATE_NON_COMBAT;
}

bool SscSpreadRangedAction::Execute(Event /*event*/)
{
    Player* nearestPlayer = GetNearestPlayerInRadius(bot, _distance);
    return nearestPlayer && FleePosition(nearestPlayer->GetPosition(), _distance);
}

// Trash

bool UnderbogColossusEscapeToxicPoolAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_FORCED;
    if (IsWaitingForLastMove(priority))
        return false;

    Position pool;
    if (!GetToxicPoolPosition(botAI, pool))
        return false;

    constexpr float moveDist = 5.0f;
    float stepX;
    float stepY;
    float stepZ;
    if (!FindHazardEscapeStep(bot, pool, moveDist, stepX, stepY, stepZ))
        return false;

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, stepZ, false, false, false, false, priority, true, false);
}

bool GreyheartTidecallerMarkWaterElementalTotemAction::Execute(Event /*event*/)
{
    return MarkTargetWithSkull(bot, GetWaterElementalTotem(botAI));
}

// Hydross the Unstable <Duke of Currents>

bool HydrossTheUnstablePositionAndSwapTanksAction::Execute(Event /*event*/)
{
    Unit* hydross = GetSscBoss(bot, SscBosses::DATA_HYDROSS_THE_UNSTABLE);
    if (!hydross)
        return false;

    bool const myPhase = _frostTank ?
        IsHydrossInFrostPhase(hydross) : IsHydrossInNaturePhase(hydross);
    Position const& myPosition = _frostTank ?
        HYDROSS_FROST_TANK_POSITION : HYDROSS_NATURE_TANK_POSITION;

    if (!myPhase)
    {
        if (GetHydrossDpsHoldWindow(hydross) == HydrossDpsHoldWindow::BeforePhaseChange)
            return StepTo(GetHydrossHandoffPosition(_frostTank), hydross);

        return StepTo(myPosition, hydross);
    }

    bool const markMaxed = CanHydrossMarkBeMaxed(hydross) &&
        (_frostTank ? HasMarkOfHydrossAt100Percent(bot) : HasMarkOfCorruptionAt100Percent(bot));

    if (!markMaxed)
    {
        if (AI_VALUE(Unit*, "current target") != hydross)
            return Attack(hydross);

        if (hydross->GetVictim() != bot || !bot->IsWithinMeleeRange(hydross))
            return false;

        return StepTo(myPosition, hydross);
    }

    if (hydross->GetVictim() != bot || !bot->IsWithinMeleeRange(hydross))
        return false;

    Position const& otherPosition = _frostTank ?
        HYDROSS_NATURE_TANK_POSITION : HYDROSS_FROST_TANK_POSITION;
    SscInstanceState const* state = FindSscState(hydross->GetInstanceId());
    if (!state)
        return false;

    std::optional<uint32> const& markMaxedMs =
        _frostTank ? state->hydrossFrostMarkMaxedMs : state->hydrossNatureMarkMaxedMs;

    if (markMaxedMs && getMSTimeDiff(*markMaxedMs, getMSTime()) >= HYDROSS_HANDOFF_DELAY_MS)
        return StepTo(otherPosition, hydross);

    StopAttackingAndChanneling(bot);
    return true;
}

bool HydrossTheUnstablePositionAndSwapTanksAction::StepTo(Position const& position, Unit* hydross)
{
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(bot, position, SSC_ARRIVAL_DISTANCE, hydross, moveX, moveY, backwards))
        return false;

    return MoveTo(
        SSC_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool HydrossTheUnstableMisdirectToTankAction::Execute(Event /*event*/)
{
    Unit* hydross = GetSscBoss(bot, SscBosses::DATA_HYDROSS_THE_UNSTABLE);
    if (!hydross)
        return false;

    Player* tank = IsHydrossInFrostPhase(hydross) ?
        GetGroupMainTank(bot) : GetGroupAssistTank(bot, 0);
    if (!tank || !tank->IsAlive())
        return false;

    return MisdirectToTank(botAI, hydross, tank);
}

bool HydrossTheUnstableStopAttackingAction::Execute(Event event)
{
    if (!PlayerbotAI::IsTank(bot))
        return SscStopAttackingAction::Execute(event);

    Unit* hydross = GetSscBoss(bot, SscBosses::DATA_HYDROSS_THE_UNSTABLE);
    return hydross && StopAttackingTarget(bot, hydross);
}

bool HydrossTheUnstableSelectTargetForHoldAction::Execute(Event event)
{
    if (!IsHydrossAddTank(bot))
        return SscSelectTargetForHoldAction::Execute(event);

    return SelectTarget(botAI, AI_VALUE(Unit*, "tank target"));
}

bool HydrossTheUnstableManagePhaseTimersAction::Execute(Event /*event*/)
{
    Unit* hydross = GetSscBoss(bot, SscBosses::DATA_HYDROSS_THE_UNSTABLE);
    if (!hydross)
        return false;

    uint32 const instanceId = hydross->GetInstanceId();
    uint32 const now = getMSTime();

    // Check Hydross's tank for the 100% Mark instead of the bot itself, which is the mechanic
    // tracker, because the bot won't have the Mark if it died and was resurrected.
    Unit* victim = hydross->GetVictim();
    Player* marked = victim && victim->IsPlayer() ? victim->ToPlayer() : bot;

    SscInstanceState& state = SscState(instanceId);
    bool updated = false;

    if (IsHydrossInFrostPhase(hydross))
    {
        updated |= EmplaceIfUnset(state.hydrossFrostPhaseStartMs, now);
        updated |= ResetIfSet(state.hydrossNaturePhaseStartMs);
        updated |= ResetIfSet(state.hydrossNatureMarkMaxedMs);

        if (!state.hydrossFrostMarkMaxedMs && CanHydrossMarkBeMaxed(hydross) &&
            HasMarkOfHydrossAt100Percent(marked))
        {
            updated |= EmplaceIfUnset(state.hydrossFrostMarkMaxedMs, now);
        }
    }
    else // Nature phase
    {
        updated |= EmplaceIfUnset(state.hydrossNaturePhaseStartMs, now);
        updated |= ResetIfSet(state.hydrossFrostPhaseStartMs);
        updated |= ResetIfSet(state.hydrossFrostMarkMaxedMs);

        if (!state.hydrossNatureMarkMaxedMs && CanHydrossMarkBeMaxed(hydross) &&
            HasMarkOfCorruptionAt100Percent(marked))
        {
            updated |= EmplaceIfUnset(state.hydrossNatureMarkMaxedMs, now);
        }
    }

    return updated;
}

bool HydrossTheUnstableSetPetStanceAction::Execute(Event /*event*/)
{
    Unit* hydross = GetSscBoss(bot, SscBosses::DATA_HYDROSS_THE_UNSTABLE);
    return hydross &&
        SetMinionStancesForHold(bot, IsHydrossPetHoldActive(hydross), _previousReactStates);
}

bool HydrossTheUnstableSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}

// The Lurker Below

// Runnin', runnin', runnin', I'm runnin' over here, run, run, run-run, run.
bool TheLurkerBelowRunAroundBehindBossAction::Execute(Event /*event*/)
{
    Unit* lurker = GetSscBoss(bot, SscBosses::DATA_THE_LURKER_BELOW);
    if (!lurker)
        return false;

    constexpr float pi = static_cast<float>(M_PI);

    // Everyone gets a radius between 20 and 22 yd from their GUID, so the running looks a bit more
    // natural, but the main tank always gets 20 because they start at the worst position.
    uint32 const seed = bot->GetGUID().GetCounter();
    float const runRadius = PlayerbotAI::IsMainTank(bot) ? LURKER_SPOUT_RUN_RADIUS_MIN :
        LURKER_SPOUT_RUN_RADIUS_MIN +
            (LURKER_SPOUT_RUN_RADIUS_MAX - LURKER_SPOUT_RUN_RADIUS_MIN) * (seed % 100) / 100.0f;

    float const distance = bot->GetExactDist2d(lurker);
    float const botAngle = std::atan2(
        bot->GetPositionY() - lurker->GetPositionY(), bot->GetPositionX() - lurker->GetPositionX());
    float const relative = Position::NormalizeOrientation(botAngle - lurker->GetOrientation());
    bool const inArc = std::fabs(relative - pi) <= LURKER_SPOUT_RUN_ARC_HALF_WIDTH;

    float const lurkerX = lurker->GetPositionX();
    float const lurkerY = lurker->GetPositionY();
    float const lurkerZ = lurker->GetPositionZ();

    // Lurker is spinning: Bots will not advance more than 30° past directly behind the boss
    // because bots are smart and can otherwise lap the spin with Sprint/Spirit Walk.
    if (int8 const spin = GetLurkerSpoutSpin(lurker))
    {
        float const aheadOfBeam = spin > 0 ? relative : 2.0f * pi - relative;
        float const room = pi + LURKER_SPOUT_RUN_OVERTAKE_MARGIN - aheadOfBeam;
        float const stepAngle = std::min(LURKER_SPOUT_RUN_STEP / runRadius, room);
        constexpr float minStep = 2.0f;
        if (stepAngle * runRadius < minStep)
            return false;

        float const radialStep = std::clamp(
            runRadius - distance, -LURKER_SPOUT_RUN_STEP, LURKER_SPOUT_RUN_STEP);
        float const moveRadius = distance + radialStep;
        float const moveAngle = botAngle + spin * stepAngle;

        constexpr MovementPriority spinPriority = MovementPriority::MOVEMENT_FORCED;
        if (IsWaitingForLastMove(spinPriority))
            return false;

        return MoveStraightTo(
            botAI, lurkerX + moveRadius * std::cos(moveAngle),
            lurkerY + moveRadius * std::sin(moveAngle), lurkerZ, spinPriority);
    }

    // Lurker is winding up, and the bot is behind the boss: Get to the right radius and wait for
    // the direction of the spin to be determined.
    if (inArc)
    {
        if (std::fabs(distance - runRadius) < LURKER_SPOUT_RUN_RADIAL_DEADZONE)
            return false;

        return MoveTo(
            SSC_MAP_ID, lurkerX + runRadius * std::cos(botAngle),
            lurkerY + runRadius * std::sin(botAngle), lurkerZ, false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false);
    }

    // Lurker is winding up, and the bot is in front of him: Make one far move to the nearer arc
    // edge, at a lower movement priority than the run during the spin so this can be overridden.
    int8 const direction = relative < pi ? 1 : -1;
    float const edgeAngle =
        lurker->GetOrientation() + pi - direction * LURKER_SPOUT_RUN_ARC_HALF_WIDTH;
    float const edgeX = lurkerX + runRadius * std::cos(edgeAngle);
    float const edgeY = lurkerY + runRadius * std::sin(edgeAngle);

    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    if (DoesPathRoundLurker(bot, lurker, edgeX, edgeY, lurkerZ, direction))
    {
        return MoveTo(
            SSC_MAP_ID, edgeX, edgeY, lurkerZ, false, false, false, false, priority, true, false);
    }

    float const stepAngle = botAngle + direction * LURKER_SPOUT_RUN_STEP / runRadius;
    return MoveStraightTo(
        botAI, lurkerX + runRadius * std::cos(stepAngle),
        lurkerY + runRadius * std::sin(stepAngle), lurkerZ, priority);
}

bool TheLurkerBelowPositionMainTankAction::Execute(Event /*event*/)
{
    Unit* lurker = GetSscBoss(bot, SscBosses::DATA_THE_LURKER_BELOW);
    if (!lurker)
        return false;

    if (AI_VALUE(Unit*, "current target") != lurker)
        return Attack(lurker);

    if (lurker->GetVictim() != bot)
        return false;

    Position const& position = LURKER_MAIN_TANK_POSITION;
    if (bot->GetExactDist2d(position) <= SSC_ARRIVAL_DISTANCE)
        return false;

    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    constexpr float pathTolerance = 3.0f;
    float const pathLength = GetArrivingPathLength(
        bot, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        pathTolerance);

    constexpr float maxDetourFactor = 1.5f;
    float const distance = bot->GetExactDist2d(position);
    if (pathLength < 0.0f || pathLength > distance * maxDetourFactor)
    {
        return MoveStraightTo(
            botAI, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
            priority);
    }

    return MoveTo(
        SSC_MAP_ID, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        false, false, false, false, priority, true, false);
}

bool TheLurkerBelowSpreadRangedInArcAction::Execute(Event /*event*/)
{
    Unit* lurker = GetSscBoss(bot, SscBosses::DATA_THE_LURKER_BELOW);
    if (!lurker)
        return false;

    if (!_rangedPosition)
    {
        constexpr float arcSpan = 2.0f * M_PI / 3.0f;
        constexpr float arcCenter = 5.592f; // Measured in game to be across from the main tank.
        float angle;
        if (!GetRangedArcAngle(bot, arcCenter, arcSpan, angle))
            return false;

        float const targetX =
            lurker->GetPositionX() + LURKER_RANGED_CLEARANCE * std::cos(angle);
        float const targetY =
            lurker->GetPositionY() + LURKER_RANGED_CLEARANCE * std::sin(angle);

        _rangedPosition = Position(targetX, targetY, lurker->GetPositionZ());
    }

    Position const& position = *_rangedPosition;
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, position, LURKER_RANGED_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
    {
        return false;
    }

    // MoveTo returns false if a step ends in the water because there is no walkable height there.
    // In that case, the bot moves all the way to its final position at once.
    if (!IsDryGround(bot, moveX, moveY))
    {
        return MoveTo(
            SSC_MAP_ID, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
            false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
    }

    return MoveTo(
        SSC_MAP_ID, moveX, moveY, lurker->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

// The main tank and the first two assist tanks each pick up one Guardian, but only if all three are
// alive (human tanks count). Otherwise, bots just rely on tank assist.
bool TheLurkerBelowTanksPickUpGuardiansAction::Execute(Event /*event*/)
{
    std::vector<Unit*> const guardians = GetLurkerGuardians(botAI);
    if (guardians.empty())
        return false;

    int8 const myIndex = GetLurkerGuardianTankIndex(botAI);
    if (myIndex < 0)
        return false;

    Unit* guardian = botAI->GetUnit(ClaimGuardianForTank(guardians, myIndex));
    if (!guardian || !guardian->IsAlive())
        return false;

    if (AI_VALUE(Unit*, "current target") != guardian)
        return Attack(guardian);

    if (guardian->GetVictim() == bot)
        return false;

    return CastTankTaunt(botAI, guardian);
}

ObjectGuid TheLurkerBelowTanksPickUpGuardiansAction::ClaimGuardianForTank(
    std::vector<Unit*> const& guardians, int8 myIndex)
{
    std::optional<LurkerGuardianTankAssignments>& assignmentsField =
        SscState(bot->GetInstanceId()).lurkerGuardianTankAssignments;
    LurkerGuardianTankAssignments& assignments =
        assignmentsField ? *assignmentsField : assignmentsField.emplace();
    ObjectGuid& assignedGuid = assignments[myIndex];

    if (std::any_of(guardians.begin(), guardians.end(),
            [&assignedGuid](Unit* guardian) { return guardian->GetGUID() == assignedGuid; }))
    {
        return assignedGuid;
    }

    assignedGuid = ObjectGuid::Empty;

    for (Unit* guardian : guardians)
    {
        if (std::find(assignments.begin(), assignments.end(), guardian->GetGUID()) ==
            assignments.end())
        {
            assignedGuid = guardian->GetGUID();
            break;
        }
    }

    return assignedGuid;
}

bool TheLurkerBelowMeleeMoveDirectlyToTargetAction::Execute(Event /*event*/)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    if (bot->IsWithinMeleeRange(target))
        return false;

    Unit* lurker = GetSscBoss(bot, SscBosses::DATA_THE_LURKER_BELOW);
    if (!lurker)
        return false;

    bool const toWalkway = ShouldGoToLurkerWalkway(bot, lurker, target);

    if (!toWalkway && !IsDryGround(bot, target->GetPositionX(), target->GetPositionY()))
        return false;

    Unit* anchor = toWalkway ? lurker : target;
    float const anchorDistance = toWalkway ? LURKER_WALKWAY_RADIUS : 0.0f;
    float const angle = anchor->GetAngle(bot);
    float const destX = anchor->GetPositionX() + std::cos(angle) * anchorDistance;
    float const destY = anchor->GetPositionY() + std::sin(angle) * anchorDistance;
    float const destZ = anchor->GetPositionZ();

    // FORCED stops TheLurkerBelowMeleeCannotReachTargetTrigger from firing again during this move.
    MovementPriority const priority = target == lurker ?
        MovementPriority::MOVEMENT_FORCED : MovementPriority::MOVEMENT_COMBAT;
    return MoveTo(
        SSC_MAP_ID, destX, destY, destZ, false, false, false, false, priority, true, false);
}

bool TheLurkerBelowMeleeGetOutOfWaterAction::Execute(Event /*event*/)
{
    Unit* lurker = GetSscBoss(bot, SscBosses::DATA_THE_LURKER_BELOW);
    if (!lurker)
        return false;

    constexpr MovementPriority priority = MovementPriority::MOVEMENT_FORCED;
    if (IsWaitingForLastMove(priority))
        return true;

    Unit* target = AI_VALUE(Unit*, "current target");
    float destX;
    float destY;
    float destZ;
    if (target && !ShouldGoToLurkerWalkway(bot, lurker, target) &&
        IsDryGround(bot, target->GetPositionX(), target->GetPositionY()))
    {
        destX = target->GetPositionX();
        destY = target->GetPositionY();
        destZ = target->GetPositionZ();
    }
    else
    {
        float const angle = lurker->GetAngle(bot);
        destX = lurker->GetPositionX() + std::cos(angle) * LURKER_WALKWAY_RADIUS;
        destY = lurker->GetPositionY() + std::sin(angle) * LURKER_WALKWAY_RADIUS;
        destZ = lurker->GetPositionZ();
    }

    return MoveStraightTo(botAI, destX, destY, destZ, priority);
}

// Leotheras the Blind

bool LeotherasTheBlindWarlockTankAttackDemonFormAction::Execute(Event /*event*/)
{
    Creature* leotherasDemon = GetLeotherasDemonOrShadow(botAI);
    if (!leotherasDemon)
        return false;

    if (bot->HasAura(Id(SscSpells::SPELL_VIGILANCE)))
    {
        bot->RemoveOwnedAura(
            Id(SscSpells::SPELL_VIGILANCE), ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);
    }

    if (bot->GetPowerPct(POWER_MANA) < LEOTHERAS_LIFE_TAP_MANA_PCT &&
        bot->GetHealthPct() > LEOTHERAS_LIFE_TAP_HEALTH_PCT &&
        botAI->CanCastSpell("life tap", bot) && botAI->CastSpell("life tap", bot))
    {
        return true;
    }

    uint32 const searingPain = AI_VALUE2(uint32, "spell id", "searing pain");
    return IsInSpellReach(bot, leotherasDemon, searingPain) &&
        botAI->CanCastSpell(searingPain, leotherasDemon) &&
        botAI->CastSpell(searingPain, leotherasDemon);
}

bool LeotherasTheBlindRangedKeepDistanceAction::Execute(Event /*event*/)
{
    constexpr uint32 minInterval = 0;

    if (Creature* leotherasHumanoid = GetLeotherasHumanoidToAvoid(botAI))
    {
        if (FleePosition(
                leotherasHumanoid->GetPosition(), LEOTHERAS_RANGED_CLEARANCE, minInterval))
        {
            return true;
        }
    }

    Unit* blastTarget = GetChaosBlastTargetToAvoid(botAI);
    return blastTarget && FleePosition(
        blastTarget->GetPosition(), LEOTHERAS_CHAOS_BLAST_CLEARANCE, minInterval);
}

bool LeotherasTheBlindRunAwayFromWhirlwindAction::Execute(Event /*event*/)
{
    Creature* leotherasHumanoid = GetActiveLeotherasHumanoid(botAI);
    if (!leotherasHumanoid)
        return false;

    float const currentDistance = bot->GetExactDist2d(leotherasHumanoid);
    if (currentDistance >= LEOTHERAS_WHIRLWIND_CLEARANCE)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveAway(leotherasHumanoid, LEOTHERAS_WHIRLWIND_CLEARANCE - currentDistance);
}

bool LeotherasTheBlindMeleeRunFromChaosBlastAction::Execute(Event /*event*/)
{
    if (bot->getClass() == CLASS_ROGUE &&
        botAI->CanCastSpell(Id(SscSpells::SPELL_CLOAK_OF_SHADOWS), bot) &&
        botAI->CastSpell(Id(SscSpells::SPELL_CLOAK_OF_SHADOWS), bot))
    {
        return true;
    }

    Unit* demonVictim = GetDemonTargetToAvoid(bot, GetLeotherasDemonOrShadow(botAI));
    if (!demonVictim)
        return false;

    float const currentDistance = bot->GetExactDist2d(demonVictim);
    return MoveAway(demonVictim, LEOTHERAS_CHAOS_BLAST_CLEARANCE - currentDistance);
}

bool LeotherasTheBlindDestroyInnerDemonAction::Execute(Event /*event*/)
{
    Creature* innerDemon = GetPersonalInnerDemon(botAI);
    if (!innerDemon)
        return false;

    if (AI_VALUE(Unit*, "current target") != innerDemon)
    {
        bot->CastStop();
        return Attack(innerDemon);
    }

    uint8 const botClass = bot->getClass();

    if (botClass == CLASS_DRUID && PlayerbotAI::IsTank(bot))
        return HandleFeralTankStrategy(innerDemon);

    if (botClass == CLASS_HUNTER)
        return HandleHunterStrategy(innerDemon);

    if (PlayerbotAI::IsHeal(bot))
        return HandleHealerStrategy(innerDemon);

    return false;
}

bool LeotherasTheBlindDestroyInnerDemonAction::CastOnInnerDemon(Unit* innerDemon, uint32 spellId)
{
    return IsInSpellReach(bot, innerDemon, spellId) && botAI->CanCastSpell(spellId, innerDemon) &&
        botAI->CastSpell(spellId, innerDemon);
}

bool LeotherasTheBlindDestroyInnerDemonAction::CastOnInnerDemon(Unit* innerDemon, char const* spell)
{
    return CastOnInnerDemon(innerDemon, AI_VALUE2(uint32, "spell id", spell));
}

bool LeotherasTheBlindDestroyInnerDemonAction::HandleFeralTankStrategy(Unit* innerDemon)
{
    constexpr uint32 faerieFire = Id(SscSpells::SPELL_FAERIE_FIRE_FERAL);
    if (!innerDemon->HasAura(faerieFire) && CastOnInnerDemon(innerDemon, faerieFire))
        return true;

    bool const isBelowEnrageRageThreshold = bot->GetPower(POWER_RAGE) < 700; // 70 rage
    if (isBelowEnrageRageThreshold &&
        botAI->CanCastSpell("enrage", bot) && botAI->CastSpell("enrage", bot))
    {
        return true;
    }

    if (botAI->CanCastSpell(Id(SscSpells::SPELL_DRUID_BERSERK), bot) &&
        botAI->CastSpell(Id(SscSpells::SPELL_DRUID_BERSERK), bot))
    {
        return true;
    }

    if (CastOnInnerDemon(innerDemon, "mangle (bear)"))
        return true;

    // The first cast of Faerie Fire (Feral) is to apply the armor debuff. After that, cast on
    // cooldown (but lower priority than Mangle) for rageless damage.
    if (CastOnInnerDemon(innerDemon, faerieFire))
        return true;

    Aura const* whisper = bot->GetAura(Id(SscSpells::SPELL_INSIDIOUS_WHISPER));
    if (!whisper)
        return false;

    bool const isAboveMaulRageThreshold = bot->GetPower(POWER_RAGE) > 400; // 40 rage
    constexpr int32 maulFreeUseMs = 4 * IN_MILLISECONDS;
    return (isAboveMaulRageThreshold || whisper->GetDuration() < maulFreeUseMs) &&
        CastOnInnerDemon(innerDemon, "maul");
}

// Hunters can have a bit of trouble because they need to take down their Inner Demons in melee.
// Focus on traps, their main source of damage in this situation.
bool LeotherasTheBlindDestroyInnerDemonAction::HandleHunterStrategy(Unit* innerDemon)
{
    if (!botAI->HasAura("aspect of the dragonhawk", bot) &&
        !botAI->HasAura("aspect of the hawk", bot))
    {
        if (botAI->CanCastSpell("aspect of the dragonhawk", bot) &&
            botAI->CastSpell("aspect of the dragonhawk", bot))
        {
            return true;
        }

        return botAI->CanCastSpell("aspect of the hawk", bot) &&
            botAI->CastSpell("aspect of the hawk", bot);
    }

    if (!botAI->HasAura("explosive trap effect", innerDemon))
    {
        return botAI->CanCastSpell("explosive trap", bot) &&
            botAI->CastSpell("explosive trap", bot);
    }

    return botAI->CanCastSpell("immolation trap", bot) && botAI->CastSpell("immolation trap", bot);
}

bool LeotherasTheBlindDestroyInnerDemonAction::HandleHealerStrategy(Unit* innerDemon)
{
    switch (bot->getClass())
    {
        case CLASS_DRUID:
        {
            if (bot->HasAura(Id(SscSpells::SPELL_TREE_OF_LIFE)))
            {
                bot->RemoveOwnedAura(
                    Id(SscSpells::SPELL_TREE_OF_LIFE), ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);
            }

            if (botAI->CanCastSpell("barkskin", bot) && botAI->CastSpell("barkskin", bot))
                return true;

            return CastOnInnerDemon(innerDemon, "wrath");
        }
        case CLASS_PALADIN:
        {
            if (botAI->CanCastSpell(Id(SscSpells::SPELL_AVENGING_WRATH), bot) &&
                botAI->CastSpell(Id(SscSpells::SPELL_AVENGING_WRATH), bot))
            {
                return true;
            }

            uint32 const consecration = AI_VALUE2(uint32, "spell id", "consecration");
            if (IsInSpellReach(bot, innerDemon, consecration) &&
                botAI->CanCastSpell(consecration, bot) && botAI->CastSpell(consecration, bot))
            {
                return true;
            }

            return CastOnInnerDemon(innerDemon, "exorcism") ||
                CastOnInnerDemon(innerDemon, "hammer of wrath") ||
                CastOnInnerDemon(innerDemon, "holy shock") ||
                CastOnInnerDemon(innerDemon, "judgement of light");
        }
        case CLASS_PRIEST:
        {
            return CastOnInnerDemon(innerDemon, "smite");
        }
        case CLASS_SHAMAN:
        {
            return CastOnInnerDemon(innerDemon, "earth shock") ||
                CastOnInnerDemon(innerDemon, "chain lightning") ||
                CastOnInnerDemon(innerDemon, "lightning bolt");
        }
        default:
            return false;
    }
}

bool LeotherasTheBlindFinalPhaseAttackBossAction::Execute(Event /*event*/)
{
    Creature* leotherasHumanoid = GetActiveLeotherasHumanoid(botAI);
    if (!leotherasHumanoid)
        return false;

    return AI_VALUE(Unit*, "current target") != leotherasHumanoid && Attack(leotherasHumanoid);
}

bool LeotherasTheBlindFinalPhaseSeparateBossFromDemonAction::Execute(Event /*event*/)
{
    Unit* shadowVictim = GetShadowTargetToSeparateFrom(botAI);
    if (!shadowVictim)
        return false;

    float const currentDistance = bot->GetExactDist2d(shadowVictim);
    return MoveAway(
        shadowVictim, LEOTHERAS_SHADOW_SEPARATION_DISTANCE - currentDistance, true);
}

bool LeotherasTheBlindMisdirectDemonFormToTankAction::Execute(Event /*event*/)
{
    Creature* leotherasDemon = GetLeotherasDemonOrShadow(botAI);
    if (!leotherasDemon)
        return false;

    Player* tank = GetLeotherasWarlockTank(bot);
    if (!tank)
        tank = GetGroupMainTank(bot);

    return tank && MisdirectToTank(botAI, leotherasDemon, tank);
}

bool LeotherasTheBlindSelectTargetForHoldAction::isUseful()
{
    return SscSelectTargetForHoldAction::isUseful() && !PlayerbotAI::IsTank(bot);
}

bool LeotherasTheBlindManageDpsHoldTimersAction::Execute(Event /*event*/)
{
    Unit* leotheras = GetLeotheras(botAI);
    if (!leotheras)
        return false;

    SscInstanceState& state = SscState(leotheras->GetInstanceId());
    uint32 const now = getMSTime();
    bool changed = false;

    if (IsLeotherasHumanoidPhase(botAI))
    {
        changed |= EmplaceIfUnset(state.leotherasHumanoidPhaseStartMs, now);
        changed |= TrackWhirlwindEnd(leotheras, state, now);
        changed |= ResetIfSet(state.leotherasDemonPhaseStartMs);
        changed |= ResetIfSet(state.leotherasFinalPhaseStartMs);
    }
    else if (IsLeotherasDemonPhase(botAI))
    {
        changed |= EmplaceIfUnset(state.leotherasDemonPhaseStartMs, now);
        changed |= ResetIfSet(state.leotherasHumanoidPhaseStartMs);
        changed |= ResetIfSet(state.leotherasWhirlwindEndMs);
        if (state.leotherasWhirlwindActive)
        {
            state.leotherasWhirlwindActive = false;
            changed = true;
        }
        changed |= ResetIfSet(state.leotherasFinalPhaseStartMs);
    }
    else if (IsLeotherasFinalPhase(botAI))
    {
        changed |= EmplaceIfUnset(state.leotherasFinalPhaseStartMs, now);
        changed |= TrackWhirlwindEnd(leotheras, state, now);
        changed |= ResetIfSet(state.leotherasHumanoidPhaseStartMs);
        changed |= ResetIfSet(state.leotherasDemonPhaseStartMs);
    }

    return changed;
}

// Whirlwind resets Leotheras's threat on every tick, so there's no need to hold DPS during it, just
// for a moment after it ends.
bool LeotherasTheBlindManageDpsHoldTimersAction::TrackWhirlwindEnd(
    Unit* leotheras, SscInstanceState& state, uint32 now)
{
    std::optional<uint32>& whirlwindEndMs = state.leotherasWhirlwindEndMs;
    if (IsLeotherasChannelingWhirlwind(leotheras))
    {
        bool changed = ResetIfSet(whirlwindEndMs);
        if (!state.leotherasWhirlwindActive)
        {
            state.leotherasWhirlwindActive = true;
            changed = true;
        }

        return changed;
    }

    if (state.leotherasWhirlwindActive)
    {
        state.leotherasWhirlwindActive = false;
        whirlwindEndMs = now;
        return true;
    }

    if (whirlwindEndMs && getMSTimeDiff(*whirlwindEndMs, now) >= LEOTHERAS_WHIRLWIND_DPS_HOLD_MS)
    {
        whirlwindEndMs.reset();
        return true;
    }

    return false;
}

bool LeotherasTheBlindSetPetStanceAction::Execute(Event /*event*/)
{
    Unit* leotheras = GetLeotheras(botAI);
    return leotheras && SetMinionStancesForHold(
        bot, IsLeotherasPetHoldActive(botAI, leotheras), _previousReactStates);
}

bool LeotherasTheBlindSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}

bool LeotherasTheBlindCommandPetTargetAction::Execute(Event /*event*/)
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet)
        return false;

    Unit* target = GetLeotherasPetTarget(botAI, pet);
    return target && CommandPetAttack(pet, target);
}

bool LeotherasTheBlindAnnounceClassRolesAction::Execute(Event /*event*/)
{
    return IsMechanicTrackerBot(bot, SSC_MAP_ID) && UpdateLeotherasClassRoleAnnouncement(botAI);
}

// Fathom-Lord Karathress
// The strategy uses four tanks and needs at least two to separate Caribdis.

bool FathomLordKarathressTanksPositionTargetsAction::Execute(Event /*event*/)
{
    Unit* target = nullptr;
    Position position;

    if (PlayerbotAI::IsMainTank(bot))
    {
        // Karathress is tanked by the main tank near his starting position.
        target = GetSscBoss(bot, SscBosses::DATA_FATHOM_LORD_KARATHRESS);
        position = KARATHRESS_TANK_POSITION;
    }
    else if (PlayerbotAI::IsAssistTankOfIndex(bot, 0, false))
    {
        // Caribdis is pulled far to the west in the corner by the first assist tank.
        target = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_CARIBDIS);
        position = CARIBDIS_TANK_POSITION;
    }
    else if (PlayerbotAI::IsAssistTankOfIndex(bot, 1, false))
    {
        // Sharkkis is pulled north to the other side of the ramp by the second assist tank.
        target = GetSharkkisTankTarget(botAI);
        position = SHARKKIS_TANK_POSITION;
    }
    else if (PlayerbotAI::IsAssistTankOfIndex(bot, 2, false))
    {
        // Tidalvess is pulled northwest near the pillar by the third assist tank.
        target = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_TIDALVESS);
        position = TIDALVESS_TANK_POSITION;
    }

    if (!target)
        return false;

    if (AI_VALUE(Unit*, "current target") != target)
        return Attack(target);

    if (target->GetVictim() != bot || !bot->IsWithinMeleeRange(target))
        return false;

    if (IsHoldingAnotherTanksCouncilMember(botAI, target))
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(bot, position, SSC_ARRIVAL_DISTANCE, target, moveX, moveY, backwards))
        return false;

    return MoveTo(
        SSC_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool FathomLordKarathressPositionCaribdisTankHealerAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* caribdis = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_CARIBDIS);
    if (!caribdis)
        return false;

    bool const inSight = bot->IsWithinLOSInMap(caribdis);
    if (inSight && bot->GetExactDist(caribdis) <= CARIBDIS_HEALER_MAX_DISTANCE)
        return false;

    float const stopDistance =
        inSight ? CARIBDIS_HEALER_DISTANCE : CARIBDIS_APPROACH_STOP_DISTANCE;

    float stepX;
    float stepY;
    if (!GetPathStepTowardUnit(bot, caribdis, stopDistance, PATH_STEP_DISTANCE, stepX, stepY))
        return false;

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
        priority, true, false);
}

bool FathomLordKarathressHealCaribdisTankAction::Execute(Event /*event*/)
{
    Player* tank = GetCaribdisTank(bot);
    if (!tank)
        return false;

    auto const castHeal = [&](char const* name)
    {
        uint32 const spellId = AI_VALUE2(uint32, "spell id", name);
        return IsInSpellReach(bot, tank, spellId) && botAI->CanCastSpell(spellId, tank) &&
            botAI->CastSpell(spellId, tank);
    };

    // Each class uses its main single-target heal with a cast time. Druids use Regrowth because
    // they don't get Nourish until level 80.
    switch (bot->getClass())
    {
        case CLASS_DRUID:
            // Casting Regrowth again would waste what's left of the first one, so try Swiftmend.
            return (botAI->HasAura("regrowth", tank) && castHeal("swiftmend")) ||
                castHeal("regrowth");
        case CLASS_PALADIN:
            return castHeal("holy light");
        case CLASS_PRIEST:
            return castHeal("greater heal");
        case CLASS_SHAMAN:
            return castHeal("healing wave");
        default:
            return false;
    }
}

// Misdirect priority: (1) Caribdis tank, (2) Tidalvess tank, (3) Sharkkis tank.
bool FathomLordKarathressMisdirectToTanksAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::vector<Player*> hunters;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && bot->IsInMap(member) &&
            member->getClass() == CLASS_HUNTER && GET_PLAYERBOT_AI(member))
        {
            hunters.push_back(member);
        }

        if (hunters.size() >= 3)
            break;
    }

    int hunterIndex = -1;
    for (size_t i = 0; i < hunters.size(); ++i)
    {
        if (hunters[i] == bot)
        {
            hunterIndex = static_cast<int>(i);
            break;
        }
    }
    if (hunterIndex == -1)
        return false;

    Unit* enemy = nullptr;
    Player* tank = nullptr;
    if (hunterIndex == 0)
    {
        enemy = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_CARIBDIS);
        tank = GetGroupAssistTank(bot, 0);
    }
    else if (hunterIndex == 1)
    {
        enemy = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_TIDALVESS);
        tank = GetGroupAssistTank(bot, 2);
    }
    else if (hunterIndex == 2)
    {
        enemy = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_SHARKKIS);
        tank = GetGroupAssistTank(bot, 1);
    }

    if (!enemy || !tank || !tank->IsAlive())
        return false;

    return MisdirectToTank(botAI, enemy, tank);
}

// Priority: (1) Spitfire Totem, (2) Tidalvess, (3) Caribdis (ranged only), (4) Sharkkis,
// (5) Sharkkis pet, and (6) Karathress.
bool FathomLordKarathressAssignDpsPriorityAction::Execute(Event /*event*/)
{
    // Select a target without attacking while the DPS hold is active.
    bool const isDpsHeld = IsKarathressStartDpsHoldActive(bot);

    Unit* target = nullptr;
    // Karathress gets the totem when Tidalvess dies, so it stays top priority for the whole fight.
    Unit* totem = GetNearestSpitfireTotem(botAI);
    Unit* tidalvess = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_TIDALVESS);
    Unit* caribdis = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_CARIBDIS);

    if (ShouldAttackSpitfireTotem(botAI, totem))
    {
        target = totem;
    }
    else if (tidalvess)
    {
        target = tidalvess;
    }
    else if (caribdis && PlayerbotAI::IsRanged(bot))
    {
        target = caribdis;
    }
    else if (Unit* sharkkis = GetKarathressCouncilMember(bot, SscNpcs::NPC_FATHOM_GUARD_SHARKKIS))
    {
        target = sharkkis;
    }
    else if (Unit* pet = GetSharkkisPet(bot))
    {
        target = pet;
    }
    else if (Unit* karathress = GetSscBoss(bot, SscBosses::DATA_FATHOM_LORD_KARATHRESS))
    {
        if (caribdis && karathress->GetHealthPct() <= KARATHRESS_BLESSING_HOLD_HEALTH_PCT)
        {
            if (AI_VALUE(Unit*, "current target") != karathress)
                return false;

            return StopAttackingTarget(bot, karathress);
        }

        target = karathress;
    }

    if (!target)
        return false;

    if (target == caribdis && !bot->IsWithinLOSInMap(caribdis))
        return ApproachCaribdis(caribdis);

    if (AI_VALUE(Unit*, "current target") != target)
        return isDpsHeld ? SelectTarget(botAI, target) : Attack(target);

    if (target == caribdis)
    {
        if (MarkTargetWithCross(bot, caribdis))
            return true;

        if (bot->GetExactDist(caribdis) >= CARIBDIS_TIDAL_SURGE_CLEARANCE)
            return false;

        constexpr uint32 minInterval = 0;
        return FleePosition(
            caribdis->GetPosition(), CARIBDIS_TIDAL_SURGE_CLEARANCE, minInterval);
    }

    return (!totem || target == totem) && MarkTargetWithSkull(bot, target);
}

bool FathomLordKarathressAssignDpsPriorityAction::ApproachCaribdis(Unit* caribdis)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    float stepX;
    float stepY;
    if (!GetPathStepTowardUnit(
            bot, caribdis, CARIBDIS_APPROACH_STOP_DISTANCE, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority, true,
        false);
}

bool FathomLordKarathressManageDpsTimerAction::Execute(Event /*event*/)
{
    Unit* karathress = GetSscBoss(bot, SscBosses::DATA_FATHOM_LORD_KARATHRESS);
    if (!karathress)
        return false;

    return EmplaceIfUnset(
        SscState(karathress->GetInstanceId()).karathressDpsHoldStartMs, getMSTime());
}

bool FathomLordKarathressSetPetStanceAction::Execute(Event /*event*/)
{
    return SetMinionStancesForHold(bot, IsKarathressPetHoldActive(bot), _previousReactStates);
}

bool FathomLordKarathressSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}

bool FathomLordKarathressCommandPetTargetAction::Execute(Event /*event*/)
{
    Guardian* pet = bot->GetGuardianPet();
    Unit* target = GetKarathressPetTarget(botAI, pet);
    return target && CommandPetAttack(pet, target);
}

bool FathomLordKarathressDropToGroundAfterCycloneAction::Execute(Event /*event*/)
{
    // A spline that never finished still holds the controlled slot, which causes the bot to refuse
    // every move, so the slot must be manually cleared.
    MotionMaster* mm = bot->GetMotionMaster();
    if (mm->GetMotionSlotType(MOTION_SLOT_CONTROLLED) == EFFECT_MOTION_TYPE)
    {
        mm->Clear();
        bot->StopMoving();
    }

    if (Position const* pillar = GetKarathressLedgePillar(bot))
        return StepOffPillarLedge(*pillar);

    float const x = bot->GetPositionX();
    float const y = bot->GetPositionY();
    float const floorZ = bot->GetMapHeight(x, y, bot->GetPositionZ(), true, MAX_FALL_DISTANCE);

    if (floorZ <= INVALID_HEIGHT || bot->GetPositionZ() - floorZ <= CARIBDIS_CYCLONE_DROP_HEIGHT)
        return false;

    if (!bot->movespline->Finalized())
        return false;

    return MoveTo(
        SSC_MAP_ID, x, y, floorZ, false, false, false, true, MovementPriority::MOVEMENT_FORCED,
        true, false);
}

// Move the bot straight out past the base, then straight down. This skips the core's pathfinding,
// which would start the path on the ledge and end it at the ledge's edge.
bool FathomLordKarathressDropToGroundAfterCycloneAction::StepOffPillarLedge(Position const& pillar)
{
    if (!botAI->CanMove() || !bot->movespline->Finalized())
        return false;

    float const angle = pillar.GetAngle(bot);
    float const x = pillar.GetPositionX() + KARATHRESS_PILLAR_STEP_OFF_DISTANCE * std::cos(angle);
    float const y = pillar.GetPositionY() + KARATHRESS_PILLAR_STEP_OFF_DISTANCE * std::sin(angle);
    float const startZ = bot->GetPositionZ();
    float const floorZ = bot->GetMapHeight(x, y, startZ, true, MAX_FALL_DISTANCE);
    if (floorZ <= INVALID_HEIGHT)
        return false;

    Movement::PointsArray path = {
        G3D::Vector3(bot->GetPositionX(), bot->GetPositionY(), startZ),
        G3D::Vector3(x, y, startZ),
        G3D::Vector3(x, y, floorZ),
    };

    MotionMaster* mm = bot->GetMotionMaster();
    mm->Clear();
    mm->MoveSplinePath(&path);

    float const distance = bot->GetExactDist2d(x, y) + (startZ - floorZ);
    float const delay = std::clamp(
        IN_MILLISECONDS * MoveDelay(distance) - static_cast<float>(botAI->GetReactDelay()),
        0.0f, static_cast<float>(sPlayerbotAIConfig.MaxWaitForMove));

    AI_VALUE(LastMovement&, "last movement").Set(
        SSC_MAP_ID, x, y, floorZ, bot->GetOrientation(), delay, MovementPriority::MOVEMENT_FORCED);
    return true;
}

// Morogrim Tidewalker

bool MorogrimTidewalkerPositionMainTankAction::Execute(Event /*event*/)
{
    Unit* tidewalker = GetSscBoss(bot, SscBosses::DATA_MOROGRIM_TIDEWALKER);
    if (!tidewalker)
        return false;

    if (AI_VALUE(Unit*, "current target") != tidewalker)
        return Attack(tidewalker);

    if (tidewalker->GetVictim() != bot || !bot->IsWithinMeleeRange(tidewalker))
        return false;

    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Position const& position = tidewalker->GetHealthPct() > TIDEWALKER_PHASE_2_MOVE_HEALTH_PCT ?
        TIDEWALKER_PHASE_1_TANK_POSITION : TIDEWALKER_PHASE_2_TANK_POSITION;

    float stepX;
    float stepY;
    bool backwards;
    if (!GetTankPathStep(
            bot, position, SSC_ARRIVAL_DISTANCE, tidewalker, stepX, stepY, backwards))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority, true,
        backwards);
}

// Ranged stack behind the boss in the northeast corner in phase 2. Melee do this automatically.
bool MorogrimTidewalkerStackRangedBehindBossAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* tidewalker = GetSscBoss(bot, SscBosses::DATA_MOROGRIM_TIDEWALKER);
    if (!tidewalker)
        return false;

    Position const behind = GetTidewalkerStackPoint(bot, *tidewalker);

    float stepX;
    float stepY;
    if (!GetPathStepTowardPoint(
            bot, behind, TIDEWALKER_RANGED_STACK_RADIUS, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

bool MorogrimTidewalkerReturnToBossAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* tidewalker = GetSscBoss(bot, SscBosses::DATA_MOROGRIM_TIDEWALKER);
    if (!tidewalker)
        return false;

    float stepX;
    float stepY;
    if (!GetPathStepTowardUnit(
            bot, tidewalker, TIDEWALKER_MAX_DISTANCE_FROM_BOSS, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
        priority, true, false);
}

// Lady Vashj <Coilfang Matron>

bool LadyVashjMainTankPositionBossAction::Execute(Event /*event*/)
{
    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if (!vashj)
        return false;

    if (AI_VALUE(Unit*, "current target") != vashj)
        return Attack(vashj);

    if (vashj->GetVictim() != bot || !bot->IsWithinMeleeRange(vashj))
        return false;

    if (GetLadyVashjPhase(vashj) == 1)
        return MoveToPhase1TankPosition(vashj);

    return MoveAwayFromElementalsAndStriders(vashj);
}

// Phase 1: Position Vashj in the center of the dais.
bool LadyVashjMainTankPositionBossAction::MoveToPhase1TankPosition(Unit* vashj)
{
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, VASHJ_PLATFORM_CENTER_POSITION, SSC_ARRIVAL_DISTANCE, vashj, moveX, moveY,
            backwards))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

// Phase 3: No fixed position, but move Vashj away from Enchanted Elementals and from Striders
// that are held by another tank or that are free.
bool LadyVashjMainTankPositionBossAction::MoveAwayFromElementalsAndStriders(Unit* vashj)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    constexpr float searchRadius = 25.0f;
    GuidVector const& adds = GetVashjAdds(bot);

    // Enchanted Elementals cast Surge 7.5 yd from Vashj, center to center, plus 0.35 yd for each
    // stack she has, so this leaves some room.
    constexpr float enchantedClearance = 12.0f;
    std::vector<Unit*> units;
    bool tooClose = false;
    for (ObjectGuid const& guid : adds)
    {
        if (guid.GetEntry() != Id(SscNpcs::NPC_ENCHANTED_ELEMENTAL))
            continue;

        Unit* enchanted = botAI->GetUnit(guid);
        if (!enchanted || !enchanted->IsAlive())
            continue;

        float const distance = vashj->GetExactDist2d(enchanted);
        if (distance > searchRadius)
            continue;

        units.push_back(enchanted);
        if (distance < enchantedClearance)
            tooClose = true;
    }

    // Panic fears within 11 yd, so this tries to keep melee DPS behind Vashj out of range as well.
    constexpr float striderClearance = VASHJ_STRIDER_PANIC_RADIUS + 7.0f;
    for (ObjectGuid const& guid : adds)
    {
        if (guid.GetEntry() != Id(SscNpcs::NPC_COILFANG_STRIDER))
            continue;

        Unit* strider = botAI->GetUnit(guid);
        if (!strider || !strider->IsAlive() || strider->GetVictim() == bot)
            continue;

        float const distance = vashj->GetExactDist2d(strider);
        if (distance > searchRadius)
            continue;

        units.push_back(strider);
        if (distance < striderClearance)
            tooClose = true;
    }

    if (!tooClose)
        return false;

    float stepX;
    float stepY;
    float stepZ;
    bool backwards;
    if (!FindVashjDaisStepAwayFromUnits(
            bot, units, vashj, VASHJ_NORTH_ROCK_CLEARANCE, stepX, stepY, stepZ, backwards,
            &GetToxicSporePositions(botAI), TOXIC_SPORES_TANK_CLEARANCE))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, stepZ, false, false, false, false, priority, true, backwards);
}

// Ranged spread on a 25 yd semicircle west of the platform center, so bots with Static Charge have
// room to get away.
bool LadyVashjPhase1SpreadRangedInArcAction::Execute(Event /*event*/)
{
    if (!_rangedPosition)
    {
        constexpr float arcCenter = M_PI / 2.0f; // west
        constexpr float arcSpan = M_PI; // 180°
        float angle;
        if (!GetRangedArcAngle(bot, arcCenter, arcSpan, angle))
            return false;

        Position const& center = VASHJ_PLATFORM_CENTER_POSITION;
        constexpr float radius = 25.0f;
        float const targetX = center.GetPositionX() + radius * std::cos(angle);
        float const targetY = center.GetPositionY() + radius * std::sin(angle);

        float targetZ = bot->GetMapHeight(targetX, targetY, center.GetPositionZ());
        if (targetZ <= INVALID_HEIGHT)
            targetZ = center.GetPositionZ();

        _rangedPosition = Position(targetX, targetY, targetZ);
    }

    if (bot->GetExactDist2d(*_rangedPosition) <= SSC_ARRIVAL_DISTANCE)
    {
        _reachedRangedPosition = true;
        return false;
    }

    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    float stepX;
    float stepY;
    if (!GetPathStepTowardPoint(
            bot, *_rangedPosition, SSC_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
        priority, true, false);
}

// Fills the slots in group order at the start of phase 2. After that, spare bots take any slot that
// is empty or whose holder died or left.
bool LadyVashjAssignStationSlotsAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    std::optional<VashjStationHolders>& holdersField =
        SscState(bot->GetInstanceId()).vashjStationHolders;
    VashjStationHolders& holders = holdersField ? *holdersField : holdersField.emplace();
    auto holdsSlot = [&holders](ObjectGuid guid)
    {
        return std::any_of(holders.begin(), holders.end(), [guid](auto const& station)
        {
            return std::find(station.begin(), station.end(), guid) != station.end();
        });
    };

    std::vector<Player*> rangedSpares;
    std::vector<Player*> healerSpares;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !bot->IsInMap(member) ||
            !GET_PLAYERBOT_AI(member) || holdsSlot(member->GetGUID()))
        {
            continue;
        }

        if (PlayerbotAI::IsRangedDps(member))
            rangedSpares.push_back(member);
        else if (PlayerbotAI::IsHeal(member))
            healerSpares.push_back(member);
    }

    bool changed = false;
    size_t nextRanged = 0;
    size_t nextHealer = 0;
    for (VashjStationSlot const& slot : GetVashjStationFillOrder())
    {
        ObjectGuid& holder = holders[slot.station][slot.slot];
        if (IsLiveVashjStationHolder(bot, holder))
            continue;

        bool const isHealerSlot = slot.slot == VASHJ_STATION_HEALER_SLOT;
        std::vector<Player*> const& spares = isHealerSlot ? healerSpares : rangedSpares;
        size_t& next = isHealerSlot ? nextHealer : nextRanged;
        if (next >= spares.size())
            continue;

        holder = spares[next++]->GetGUID();
        changed = true;
    }

    return changed;
}

bool LadyVashjPhase2PositionAtStationAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Position const* stationPosition =
        GetVashjStationPositionToReturnTo(bot, AI_VALUE(Unit*, "current target"));
    if (!stationPosition)
        return false;

    float stepX;
    float stepY;
    if (!GetPathStepTowardPoint(
            bot, *stationPosition, SSC_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
        priority, true, false);
}

bool LadyVashjPhase3PositionRangedAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if (!vashj || !IsVashjPhase3RangedTooClose(bot, vashj))
        return false;

    std::vector<Unit*> avoid;
    if (bot->GetExactDist2d(vashj) < VASHJ_PHASE_3_RANGED_CLEARANCE)
        avoid.push_back(vashj);
    else
        avoid = GetOtherLivingGroupMembers(bot);

    float stepX;
    float stepY;
    float stepZ;
    bool backwards;
    if (!FindVashjDaisStepAwayFromUnits(
            bot, avoid, nullptr, VASHJ_STANDING_ROCK_CLEARANCE, stepX, stepY, stepZ,
            backwards, &GetToxicSporePositions(botAI)))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, stepZ, false, false, false, false, priority, true, backwards);
}

bool LadyVashjPhase3MoveIntoSightAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if (!vashj)
        return false;

    float stepX;
    float stepY;
    if (!GetPathStepTowardUnit(
            bot, vashj, VASHJ_PHASE_3_RANGED_STEP_STOP_DISTANCE, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
        priority, true, false);
}

bool LadyVashjAssignGroundingShamanAction::Execute(Event /*event*/)
{
    Player* shaman = FindVashjGroundingShaman(bot);
    if (!shaman)
        return false;

    SscState(bot->GetInstanceId()).vashjGroundingShaman = shaman->GetGUID();
    return true;
}

// The grounding shaman keeps Grounding Totem up for the main tank to absorb Shock Blast.
bool LadyVashjSetGroundingTotemInMainTankGroupAction::Execute(Event /*event*/)
{
    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank)
        return false;

    if (mainTank->HasAura(Id(SscSpells::SPELL_GROUNDING_TOTEM_EFFECT)))
        return false;

    // Grounding Totem Effect has a 30 yd range, but totems are dropped 3 yd away from the shaman.
    constexpr float maxDistFromTank = 27.0f;
    if (bot->GetDistance(mainTank) > maxDistFromTank)
    {
        Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
        if (!vashj || ShouldAvoidVashjStaticCharge(bot, vashj))
            return false;

        // Moving 2 yd closer than the effect range compensates for the movement distance being
        // measured in 2D while the condition to move is measured in 3D.
        return MoveTo(mainTank, maxDistFromTank - 2.0f, MovementPriority::MOVEMENT_COMBAT);
    }

    constexpr uint32 groundingTotem = Id(SscSpells::SPELL_GROUNDING_TOTEM);
    return botAI->CanCastSpell(groundingTotem, bot) && botAI->CastSpell(groundingTotem, bot);
}

bool LadyVashjStaticChargeMoveAwayFromGroupAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if (!vashj || !IsInVashjStaticChargeReach(bot, vashj))
        return false;

    std::vector<Unit*> avoid;

    if (HasVashjStaticCharge(bot))
        avoid = GetOtherLivingGroupMembers(bot);
    else
        avoid.push_back(vashj->GetVictim());

    float stepX;
    float stepY;
    float stepZ;
    bool backwards;
    if (!FindVashjDaisStepAwayFromUnits(
            bot, avoid, nullptr, VASHJ_STANDING_ROCK_CLEARANCE, stepX, stepY, stepZ,
            backwards, &GetToxicSporePositions(botAI)))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, stepZ, false, false, false, false, priority, true, backwards);
}

bool LadyVashjAssignTargetPriorityAction::Execute(Event /*event*/)
{
    VashjTargetFacts facts;
    facts.vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if (!facts.vashj)
        return false;

    facts.phase = GetLadyVashjPhase(facts.vashj);
    if (facts.phase != 2 && facts.phase != 3)
        return false;

    bool const isTank = PlayerbotAI::IsTank(bot);
    facts.maxSearchRange = PlayerbotAI::IsRanged(bot) ? 60.0f : 55.0f;
    facts.maxPursueRange = facts.maxSearchRange - 5.0f;
    facts.standardSpellRange = GetStandardSpellRange(botAI);
    facts.holdsStationSlot = facts.phase == 2 && PlayerbotAI::IsRangedDps(bot);
    facts.waitForTank = facts.phase == 2 && !isTank;
    facts.oneTankEach = isTank;

    if (facts.holdsStationSlot)
        facts.tainted = GetTaintedElementalToKill(bot);

    GuidVector const& adds = GetVashjAdds(bot);
    if (PlayerbotAI::IsMelee(bot) && PlayerbotAI::IsDps(bot))
    {
        for (ObjectGuid const& guid : adds)
        {
            if (guid.GetEntry() != Id(SscNpcs::NPC_COILFANG_STRIDER))
                continue;

            Unit* strider = botAI->GetUnit(guid);
            if (strider && strider->IsAlive())
                facts.panicStriders.push_back(strider);
        }
    }

    std::vector<VashjTargetTier> const& tiers =
        GetVashjTargetTiers(bot, facts.phase, facts.tainted);

    // In phase 2, a tank keeps its own Elite even over a Strider, which the next free tank takes.
    // In phase 3, a Strider always comes first.
    Unit* currentTarget = AI_VALUE(Unit*, "current target");
    if (facts.phase == 2 && facts.oneTankEach && IsOwnAdd(currentTarget))
        return false;

    size_t currentTier = tiers.size();
    for (size_t i = 0; currentTarget && i < tiers.size(); ++i)
    {
        if (IsTargetAllowed(facts, tiers[i], currentTarget))
        {
            currentTier = i;
            break;
        }
    }

    for (size_t i = 0; i < currentTier; ++i)
    {
        Unit* candidate = GetBestTarget(facts, adds, tiers[i]);
        if (candidate && Attack(candidate))
            return true;
    }

    if (currentTier < tiers.size() || !currentTarget)
        return false;

    StandDown(botAI);
    return false;
}

bool LadyVashjAssignTargetPriorityAction::IsTargetAllowed(
    VashjTargetFacts const& facts, VashjTargetTier const& tier, Unit* unit)
{
    if (!unit || !unit->IsAlive())
        return false;

    for (Unit* strider : facts.panicStriders)
    {
        if (unit->GetExactDist(strider) <= VASHJ_STRIDER_PANIC_RADIUS + bot->GetMeleeRange(unit))
            return false;
    }

    if (tier.target == VashjTarget::TaintedElemental)
        return unit == facts.tainted;

    if (tier.target == VashjTarget::LadyVashj)
        return unit == facts.vashj;

    if (bot->GetExactDist2d(unit) > facts.maxPursueRange)
        return false;

    Position const& center = VASHJ_PLATFORM_CENTER_POSITION;
    if (facts.phase == 2 && unit->GetExactDist2d(center) > facts.maxSearchRange)
        return false;

    if (facts.holdsStationSlot &&
        !IsWithinStandardSpellRange(bot, unit, facts.standardSpellRange) &&
        !IsTankedStriderInStepInReach(bot, unit))
    {
        return false;
    }

    switch (tier.target)
    {
        case VashjTarget::EnchantedElemental:
        {
            return unit->GetEntry() == Id(SscNpcs::NPC_ENCHANTED_ELEMENTAL) &&
                facts.vashj->GetExactDist2d(unit) <= tier.maxDistanceFromVashj;
        }
        case VashjTarget::CoilfangStrider:
        case VashjTarget::CoilfangElite:
        {
            uint32 const entry = tier.target == VashjTarget::CoilfangStrider ?
                Id(SscNpcs::NPC_COILFANG_STRIDER) : Id(SscNpcs::NPC_COILFANG_ELITE);

            if (unit->GetEntry() != entry)
                return false;

            if (facts.waitForTank)
                return IsVashjAddHeldByTank(unit);

            if (!facts.oneTankEach)
                return true;

            Player* owner = GetVashjAddOwningTank(bot, unit);
            return owner ? owner == bot :
                IsNearestFreeVashjTank(bot, unit, facts.vashj, facts.phase);
        }
        case VashjTarget::ToxicSporebat:
        {
            if (unit->GetEntry() != Id(SscNpcs::NPC_TOXIC_SPOREBAT))
                return false;

            constexpr float maxSporebatHeight = 40.0f;
            if (unit->GetPositionZ() - center.GetPositionZ() > maxSporebatHeight)
                return false;

            return IsOnVashjDais(
                unit->GetPositionX(), unit->GetPositionY(), 0.0f, VASHJ_STANDING_ROCK_CLEARANCE);
        }
        default:
            return false;
    }
}

bool LadyVashjAssignTargetPriorityAction::IsBetterTarget(
    Unit* vashj, VashjTarget target, Unit* a, Unit* b)
{
    switch (target)
    {
        case VashjTarget::EnchantedElemental:
            return vashj->GetExactDist2d(a) < vashj->GetExactDist2d(b);
        case VashjTarget::CoilfangStrider:
        case VashjTarget::CoilfangElite:
            return a->GetHealthPct() < b->GetHealthPct();
        case VashjTarget::ToxicSporebat:
            return bot->GetDistance(a) < bot->GetDistance(b);
        default:
            return false;
    }
}

Unit* LadyVashjAssignTargetPriorityAction::GetBestTarget(
    VashjTargetFacts const& facts, GuidVector const& adds, VashjTargetTier const& tier)
{
    SscNpcs npc;
    switch (tier.target)
    {
        case VashjTarget::TaintedElemental:
            return IsTargetAllowed(facts, tier, facts.tainted) ? facts.tainted : nullptr;
        case VashjTarget::LadyVashj:
            return IsTargetAllowed(facts, tier, facts.vashj) ? facts.vashj : nullptr;
        case VashjTarget::EnchantedElemental:
            npc = SscNpcs::NPC_ENCHANTED_ELEMENTAL;
            break;
        case VashjTarget::CoilfangElite:
            npc = SscNpcs::NPC_COILFANG_ELITE;
            break;
        case VashjTarget::CoilfangStrider:
            npc = SscNpcs::NPC_COILFANG_STRIDER;
            break;
        case VashjTarget::ToxicSporebat:
            npc = SscNpcs::NPC_TOXIC_SPOREBAT;
            break;
        default:
            return nullptr;
    }

    Unit* best = nullptr;
    for (ObjectGuid const& guid : adds)
    {
        if (guid.GetEntry() != Id(npc))
            continue;

        Unit* unit = botAI->GetUnit(guid);
        if (IsTargetAllowed(facts, tier, unit) &&
            (!best || IsBetterTarget(facts.vashj, tier.target, unit, best)))
        {
            best = unit;
        }
    }

    return best;
}

bool LadyVashjAssignTargetPriorityAction::IsOwnAdd(Unit* target)
{
    if (!target || !target->IsAlive())
        return false;

    if (target->GetEntry() != Id(SscNpcs::NPC_COILFANG_ELITE) &&
        target->GetEntry() != Id(SscNpcs::NPC_COILFANG_STRIDER))
    {
        return false;
    }

    return GetVashjAddOwningTank(bot, target) == bot;
}

// Fear Ward makes Striders tankable. This simulates the real-life strategy of meleeing a Strider
// in an Ogre Suit (due to the extended combat reach). Well, that's me rationalizing cheating.
bool LadyVashjTankApplyFearWardAction::Execute(Event /*event*/)
{
    return bot->AddAura(Id(SscSpells::SPELL_FEAR_WARD), bot);
}

bool LadyVashjPositionCoilfangStriderAction::Execute(Event /*event*/)
{
    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if (!vashj)
        return false;

    int8 const phase = GetLadyVashjPhase(vashj);
    Unit* strider = AI_VALUE(Unit*, "current target");
    if (!ShouldPositionVashjStrider(bot, strider, vashj, phase))
        return false;

    // If the main tank is holding a Strider when entering phase 3, another tank must taunt it off
    // so that the main tank is holding Vashj only.
    if (strider->GetVictim() != bot)
        return CastTankTaunt(botAI, strider);

    if (phase == 2)
        return MoveStriderToHoldPosition(strider);

    return MoveStriderAwayFromVashj(strider, vashj);
}

bool LadyVashjPositionCoilfangStriderAction::MoveStriderToHoldPosition(Unit* strider)
{
    float stepX;
    float stepY;
    bool backwards;
    if (!GetStepToBringTankedUnitTo(
            bot, strider, GetVashjStriderHoldPosition(*strider), VASHJ_ADD_TANK_ARRIVAL_DISTANCE,
            stepX, stepY, backwards))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool LadyVashjPositionCoilfangStriderAction::MoveStriderAwayFromVashj(
    Unit* strider, Unit* vashj)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    float stepX;
    float stepY;
    float stepZ;
    bool backwards;
    if (!FindVashjDaisStepAwayFromUnits(
            bot, { vashj }, strider, VASHJ_STANDING_ROCK_CLEARANCE, stepX, stepY, stepZ,
            backwards, &GetToxicSporePositions(botAI)))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, stepZ, false, false, false, false, priority, true, backwards);
}

// Two locations: (1) 12 yd in front of the north rock's tip, and (2) southeast of the dais middle.
bool LadyVashjPositionCoilfangEliteAction::Execute(Event /*event*/)
{
    Unit* elite = AI_VALUE(Unit*, "current target");
    if (!elite || elite->GetEntry() != Id(SscNpcs::NPC_COILFANG_ELITE) ||
        elite->GetVictim() != bot)
    {
        return false;
    }

    float stepX;
    float stepY;
    bool backwards;
    if (!GetStepToBringTankedUnitTo(
            bot, elite, GetVashjEliteTankPosition(*elite), VASHJ_ADD_TANK_ARRIVAL_DISTANCE,
            stepX, stepY, backwards))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool LadyVashjTankWaitInTheMiddleAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if (!vashj)
        return false;

    float stepX;
    float stepY;
    if (!GetPathStepTowardUnit(
            bot, vashj, VASHJ_IDLE_TANK_DISTANCE, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
        priority, true, false);
}

// Assigned when an elemental spawns, and again if the looter dies before it does.
bool LadyVashjAssignTaintedCoreLooterAction::Execute(Event /*event*/)
{
    Unit* tainted = FindThreatTarget(bot, "tainted elemental");
    if (!tainted)
        return false;

    int8 const station = GetNearestVashjStation(tainted);
    Player* looter = FindTaintedCoreLooter(bot, tainted, station);
    if (!looter)
        return false;

    SscState(bot->GetInstanceId()).vashjTaintedCoreLooter =
        TaintedCoreLooter{ tainted->GetGUID(), looter->GetGUID(), station };

    VashjCorePassingChain* chain = GetVashjCorePassingChain(bot);
    if (!chain || chain->tainted != tainted->GetGUID())
    {
        PlanVashjCorePassingChain(bot, tainted, looter);
    }
    else
    {
        chain->originBot = looter->GetGUID();
        if (int8 const index = GetVashjCoreCatcherIndex(*chain, looter); index >= 0)
            ReassignVashjCoreCatcher(bot, *chain, static_cast<size_t>(index));
    }

    return true;
}

// From a station, the edge of the dais usually blocks LoS to the Tainted Elemental spawn points.
// AttackAction::Attack rejects targets out of LoS, so this action moves the bot into range and LoS.
bool LadyVashjAttackTaintedElementalAction::Execute(Event /*event*/)
{
    Unit* tainted = GetTaintedElementalToKill(bot);
    if (!tainted)
        return false;

    constexpr float stopDistance = 3.0f;
    if (!IsWithinStandardSpellRange(botAI, tainted) || !bot->IsWithinLOSInMap(tainted))
    {
        constexpr MovementPriority priority = MovementPriority::MOVEMENT_FORCED;
        if (IsWaitingForLastMove(priority))
            return bot->isMoving();

        float stepX;
        float stepY;
        if (!GetPathStepTowardUnit(bot, tainted, stopDistance, PATH_STEP_DISTANCE, stepX, stepY))
            return false;

        bool const moved = MoveTo(
            SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority,
            true, false);

        return moved || bot->isMoving();
    }

    if (AI_VALUE(Unit*, "current target") != tainted)
        return Attack(tainted);

    return false;
}

// The looter sends the loot packets itself. The standard loot action would skip the Core because
// bots deem it worthless (ITEM_USAGE_NONE).
bool LadyVashjLootTaintedCoreAction::Execute(Event /*event*/)
{
    Creature* tainted = GetAssignedTaintedElemental(bot);
    if (!tainted)
        return false;

    if (bot->GetDistance(tainted) > VASHJ_CORE_LOOT_RANGE)
    {
        constexpr float rangeMargin = 0.5f;
        float const stopDistance =
            VASHJ_CORE_LOOT_RANGE + bot->GetCombatReach() + tainted->GetCombatReach() - rangeMargin;

        constexpr MovementPriority priority = MovementPriority::MOVEMENT_FORCED;
        if (IsWaitingForLastMove(priority))
            return false;

        float stepX;
        float stepY;
        if (!GetPathStepTowardUnit(bot, tainted, stopDistance, PATH_STEP_DISTANCE, stepX, stepY))
            return false;

        return MoveTo(
            SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority,
            true, false);
    }

    if (tainted->IsAlive())
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && HasTaintedCore(member))
            return false;
    }

    int8 const coreSlot = GetTaintedCoreLootSlot(tainted);
    if (coreSlot < 0)
        return false;

    if (!bot->isAllowedToLoot(tainted))
        return false;

    WorldPacket* openPacket = new WorldPacket(CMSG_LOOT, 8);
    *openPacket << tainted->GetGUID();
    bot->GetSession()->QueuePacket(openPacket);

    WorldPacket* storePacket = new WorldPacket(CMSG_AUTOSTORE_LOOT_ITEM, 1);
    *storePacket << static_cast<uint8>(coreSlot);
    bot->GetSession()->QueuePacket(storePacket);

    WorldPacket* releasePacket = new WorldPacket(CMSG_LOOT_RELEASE, 8);
    *releasePacket << tainted->GetGUID();
    bot->GetSession()->QueuePacket(releasePacket);

    botAI->SetNextCheckDelay(sPlayerbotAIConfig.LootDelay); // 1s default, for realism before throw.
    return true;
}

bool LadyVashjPassTheTaintedCoreAction::Execute(Event /*event*/)
{
    VashjCorePassingChain* chain = GetVashjCorePassingChain(bot);
    if (!chain || chain->failed)
        return false;

    int8 const index = GetVashjCoreCatcherIndex(*chain, bot);
    Item* core =
        HasTaintedCore(bot) ? bot->GetItemByEntry(Id(SscItems::ITEM_TAINTED_CORE)) : nullptr;
    if (!core)
        return index >= 0 && MoveToCorePosition(*chain, index);

    GameObject* generator = botAI->GetGameObject(chain->generator);

    if (index > chain->reached)
        chain->reached = index;

    if (!generator || generator->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
    {
        ReplanVashjCorePassingChain(bot, *chain, ObjectGuid::Empty);
        return true;
    }

    if (generator->IsAtInteractDistance(*bot, generator->GetInteractionDistance()))
        return UseCoreOnGenerator(core, generator);

    size_t const next = static_cast<size_t>(index + 1);
    if (next >= chain->catchers.size())
    {
        ReplanVashjCorePassingChain(bot, *chain, ObjectGuid::Empty);
        return true;
    }

    return ThrowCore(*chain, next, core, generator);
}

bool LadyVashjPassTheTaintedCoreAction::MoveToCorePosition(VashjCorePassingChain& chain, int8 index)
{
    size_t const next = static_cast<size_t>(index + 1);
    bool const last = next == chain.catchers.size();
    float const arrival = GetVashjCorePositionArrivalDistance(chain, index);
    VashjCoreCatcher& catcher = chain.catchers[index];

    // The second catcher is picked and moves to position simultaneously with the first.
    if (index == 0 && !last)
        ReleaseVashjCoreCatcher(bot, chain, next);

    if (bot->GetExactDist2d(catcher.position) <= arrival)
    {
        // Any third catcher (or later) does not move until the prior catcher is in position. This
        // is just to try to preserve some realism.
        if (!catcher.arrived)
        {
            catcher.arrived = true;
            if (!last)
                ReleaseVashjCoreCatcher(bot, chain, next);
        }

        return false;
    }

    constexpr MovementPriority priority = MovementPriority::MOVEMENT_FORCED;
    if (IsWaitingForLastMove(priority))
        return false;

    Position const& position = catcher.position;

    float stepX;
    float stepY;
    if (!GetPathStepTowardPoint(bot, position, arrival / 2.0f, PATH_STEP_DISTANCE, stepX, stepY))
        return false;

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority, true,
        false);
}

bool LadyVashjPassTheTaintedCoreAction::ThrowCore(
    VashjCorePassingChain& chain, size_t next, Item* core, GameObject* generator)
{
    uint32 const now = getMSTime();
    VashjCoreCatcher const& catcher = chain.catchers[next];
    Player* player = ObjectAccessor::GetPlayer(*bot, catcher.bot);
    if (!player || !player->IsAlive())
    {
        ReassignVashjCoreCatcher(bot, chain, next);
        return false;
    }

    if (chain.waitTarget != player->GetGUID())
    {
        chain.waitTarget = player->GetGUID();
        chain.waitStartMs = now;
        chain.blockedStartMs.reset();
    }

    bool const last = next + 1 == chain.catchers.size();
    constexpr float atPositionDistance = 1.5f;
    bool const atPosition = last ?
        generator->IsAtInteractDistance(*player, generator->GetInteractionDistance()) :
        player->GetExactDist2d(catcher.position) <= atPositionDistance;
    if (!atPosition)
    {
        constexpr uint32 lateMs = 10 * IN_MILLISECONDS;
        if (getMSTimeDiff(chain.waitStartMs, now) > lateMs)
            ReassignVashjCoreCatcher(bot, chain, next);

        return false;
    }

    // Throw Key (38134) throws the Core when used and has a 40 yd range (3D, edge to edge).
    if (!IsInSpellReach(bot, player, Id(SscSpells::SPELL_THROW_KEY)) ||
        !bot->IsWithinLOSInMap(player))
    {
        constexpr uint32 blockedMs = 3 * IN_MILLISECONDS;
        if (!chain.blockedStartMs)
        {
            chain.blockedStartMs = now;
        }
        else if (getMSTimeDiff(*chain.blockedStartMs, now) > blockedMs)
        {
            ReplanVashjCorePassingChain(bot, chain, ObjectGuid::Empty);
            return true;
        }

        return false;
    }

    chain.blockedStartMs.reset();

    // 2s delay between throws for realism.
    constexpr uint32 throwIntervalMs = 2 * IN_MILLISECONDS;
    if (chain.lastThrowMs && getMSTimeDiff(*chain.lastThrowMs, now) < throwIntervalMs)
        return false;

    constexpr uint8 maxThrows = 2;
    if (chain.throwTarget == player->GetGUID())
    {
        if (++chain.failedThrows >= maxThrows)
        {
            ReplanVashjCorePassingChain(bot, chain, player->GetGUID());
            return true;
        }
    }
    else
    {
        chain.failedThrows = 0;
    }

    chain.throwTarget = player->GetGUID();
    chain.lastThrowMs = now;
    botAI->ImbueItem(core, player);
    return true;
}

bool LadyVashjPassTheTaintedCoreAction::UseCoreOnGenerator(Item* core, GameObject* generator)
{
    if (bot->CanUseItem(core) != EQUIP_ERR_OK)
        return false;

    // Using the Core again would restart the cast.
    if (bot->IsNonMeleeSpellCast(false))
        return false;

    // Using the Core on a generator casts Opening (3366), which takes 5s and is canceled by direct
    // damage. GameObject::Use would skip the cast and only open the generator like a door.
    botAI->ImbueItem(core, TARGET_FLAG_GAMEOBJECT, generator->GetGUID());
    return true;
}

// Stuck and paralyzed with a Core and nowhere to throw it? Well, destroy it!
bool LadyVashjDestroyTaintedCoreAction::Execute(Event /*event*/)
{
    if (!HasTaintedCore(bot))
        return false;

    bot->DestroyItemCount(Id(SscItems::ITEM_TAINTED_CORE), -1, true);
    return true;
}

bool LadyVashjSetPetStanceAction::Execute(Event /*event*/)
{
    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    return vashj &&
        SetMinionStancesForHold(bot, ShouldVashjPetsBePassive(botAI, vashj), _previousReactStates);
}

bool LadyVashjSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}

// Pets never leave a living target on their own (PetAI::OwnerAttacked), so they would stay on
// Vashj through phase 2 and be useless. This directs them to their owner's target instead. With
// nothing useful to attack, the stance action holds them.
bool LadyVashjCommandPetTargetAction::Execute(Event /*event*/)
{
    Guardian* pet = bot->GetGuardianPet();
    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if (!pet || !vashj)
        return false;

    Unit* target = GetVashjPetTarget(botAI, pet, vashj);
    return target && CommandPetAttack(pet, target);
}

bool LadyVashjReturnToTheGroundAction::Execute(Event /*event*/)
{
    float const x = bot->GetPositionX();
    float const y = bot->GetPositionY();

    float const floorZ = bot->GetMapHeight(x, y, VASHJ_PLATFORM_CENTER_POSITION.GetPositionZ());
    if (floorZ <= INVALID_HEIGHT)
        return false;

    bot->AttackStop();
    bot->CastStop();
    bot->StopMoving();
    bot->GetMotionMaster()->Clear();
    bot->NearTeleportTo(x, y, floorZ, bot->GetOrientation());

    return true;
}

bool LadyVashjAvoidToxicSporesAction::Execute(Event /*event*/)
{
    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if (!vashj)
        return false;

    std::vector<Position> const& spores = GetToxicSporePositions(botAI);
    bool const isTanking = vashj->GetVictim() == bot;

    // A breakout is when the tank is pinned in and has to move all the way to a safe position,
    // through Toxic Spores if necessary.
    if (_breakoutPosition)
    {
        constexpr uint32 maxBreakoutMs = 12 * IN_MILLISECONDS;
        Position const breakout = *_breakoutPosition;
        bool const isStillValid = isTanking &&
            getMSTimeDiff(_breakoutStartMs, getMSTime()) < maxBreakoutMs &&
            std::none_of(spores.begin(), spores.end(), [&breakout](Position const& spore)
            {
                return spore.GetExactDist2d(breakout) < TOXIC_SPORES_TANK_CLEARANCE;
            });
        if (!isStillValid)
            _breakoutPosition.reset();
    }

    // The breakout is tank-only and forced, so this matches every move below.
    MovementPriority const priority = isTanking ?
        MovementPriority::MOVEMENT_FORCED : MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    if (_breakoutPosition && StepTowardBreakoutPosition(vashj))
        return true;

    float stepX;
    float stepY;
    float stepZ;
    bool backwards;
    float const rockClearance =
        isTanking ? VASHJ_NORTH_ROCK_CLEARANCE : VASHJ_STANDING_ROCK_CLEARANCE;
    bool found = FindVashjDaisStepAwayFromPositions(
        bot, spores, vashj, rockClearance, stepX, stepY, stepZ, backwards);

    if (!found)
    {
        auto const closest = std::min_element(spores.begin(), spores.end(),
            [this](Position const& a, Position const& b)
            {
                return bot->GetExactDist2dSq(a) < bot->GetExactDist2dSq(b);
            });

        if (closest != spores.end() && bot->GetExactDist2d(*closest) < TOXIC_SPORES_CLEARANCE)
        {
            std::vector<Position> const nearest = { *closest };
            found = FindVashjDaisStepAwayFromPositions(
                bot, nearest, vashj, rockClearance, stepX, stepY, stepZ, backwards);
        }
    }

    if (!found && isTanking)
    {
        std::optional<Position> const breakout = FindVashjTankBreakoutPosition(bot, spores);
        if (breakout)
        {
            _breakoutPosition = breakout;
            _breakoutStartMs = getMSTime();
            return StepTowardBreakoutPosition(vashj);
        }
    }

    if (!found)
        return false;

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, stepZ, false, false, false, false, priority, true, backwards);
}

bool LadyVashjAvoidToxicSporesAction::StepTowardBreakoutPosition(Unit* vashj)
{
    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    Position const breakout = *_breakoutPosition;
    float const distance = bot->GetExactDist2d(breakout);

    if (distance <= SSC_ARRIVAL_DISTANCE)
    {
        _breakoutPosition.reset();
        return false;
    }

    float const dirX = (breakout.GetPositionX() - botX) / distance;
    float const dirY = (breakout.GetPositionY() - botY) / distance;
    bool const backwards = dirX * (vashj->GetPositionX() - botX) +
        dirY * (vashj->GetPositionY() - botY) < 0.0f;
    float const moveDist = backwards ? PATH_BACKWARD_STEP_DISTANCE : PATH_STEP_DISTANCE;

    float stepX;
    float stepY;
    float stepZ;
    if (!CanTakeStepTowards(
            bot, breakout.GetPositionX(), breakout.GetPositionY(), moveDist, stepX, stepY, stepZ))
    {
        _breakoutPosition.reset();
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, stepZ, false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, backwards);
}

// Melee DPS stay in reach at the nearest angle that isn't covered by a pool. If all angles are
// covered, step away from the pools. If that doesn't work and the bot is standing in one, move
// straight out of it.
bool LadyVashjMeleeMoveAroundToxicSporesAction::Execute(Event event)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;

    // Vashj's target skips the check, because the avoid action below then moves at forced priority,
    // and a check at this action's combat priority could block a move that MoveTo would accept.
    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if ((!vashj || vashj->GetVictim() != bot) && IsWaitingForLastMove(priority))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    std::vector<Position> const& spores = GetToxicSporePositions(botAI);

    float stepX;
    float stepY;
    float stepZ;
    if (target && target->IsAlive() && GetMeleeRingStepClearOfSpores(
            bot, target, spores, TOXIC_SPORES_CLEARANCE, stepX, stepY, stepZ))
    {
        return MoveTo(
            SSC_MAP_ID, stepX, stepY, stepZ, false, false, false, false, priority, true, false);
    }

    if (!IsNearToxicSpores(botAI, TOXIC_SPORES_CLEARANCE))
        return false;

    if (LadyVashjAvoidToxicSporesAction::Execute(event))
        return true;

    if (!IsNearToxicSpores(botAI, TOXIC_SPORES_HAZARD_RADIUS) || !GetStepOutOfNearestSpore(
            bot, spores, TOXIC_SPORES_CLEARANCE, stepX, stepY, stepZ))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, stepZ, false, false, false, false, priority, true, false);
}

// Ranged move around Toxic Spores until a clear path to the target opens up, at which point
// ReachTargetAction takes over again.
bool LadyVashjRangedReachAroundToxicSporesAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* target;
    float range;
    if (!GetVashjReachBlockedBySpores(botAI, target, range))
        return false;

    float stepX;
    float stepY;
    float stepZ;
    if (!GetStepToCastRangeAroundSpores(
            bot, target, range, GetToxicSporePositions(botAI), stepX, stepY, stepZ))
    {
        return false;
    }

    return MoveTo(
        SSC_MAP_ID, stepX, stepY, stepZ, false, false, false, false, priority, true, false);
}

bool LadyVashjPaladinUseHandOfFreedomAction::Execute(Event /*event*/)
{
    Unit* vashj = GetSscBoss(bot, SscBosses::DATA_LADY_VASHJ);
    if (!vashj)
        return false;

    Player* target = GetVashjHandOfFreedomTarget(botAI, vashj);
    constexpr uint32 handOfFreedom = Id(SscSpells::SPELL_HAND_OF_FREEDOM);
    return target && IsInSpellReach(bot, target, handOfFreedom) &&
        botAI->CanCastSpell(handOfFreedom, target) && botAI->CastSpell(handOfFreedom, target);
}

bool LadyVashjRogueUseCloakOfShadowsAction::Execute(Event /*event*/)
{
    return botAI->CanCastSpell(Id(SscSpells::SPELL_CLOAK_OF_SHADOWS), bot) &&
        botAI->CastSpell(Id(SscSpells::SPELL_CLOAK_OF_SHADOWS), bot);
}
