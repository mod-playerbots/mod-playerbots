/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TKActions.h"
#include "EncounterHelpers.h"
#include "LootAction.h"
#include "LootObjectStack.h"
#include "MapCollisionData.h"
#include "MapDefines.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include "TKHelpers.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <utility>

using namespace TkHelpers;
using namespace EncounterHelpers;

// Shared

bool TempestKeepResetEncounterStatesAction::Execute(Event /*event*/)
{
    bool reset = false;

    Action* thaladredKiteAction = context->GetAction("kael'thas sunstrider kite thaladred");
    if (thaladredKiteAction &&
        static_cast<KaelthasSunstriderKiteThaladredAction*>(thaladredKiteAction)->ResetLastStep())
    {
        reset = true;
    }

    Action* kaelthasPetAction = context->GetAction("kael'thas sunstrider set pet stance");
    if (kaelthasPetAction &&
        static_cast<KaelthasSunstriderSetPetStanceAction*>(kaelthasPetAction)->ResetPetStance())
    {
        reset = true;
    }

    if (!IsMechanicTrackerBot(bot, MAP_TEMPEST_KEEP))
        return reset;

    reset |= TkResetInstance(bot->GetInstanceId());
    reset |= ClearStrategyTargetIcon(bot, RtiTargetValue::skullIndex, {
        Id(TkNpcs::NPC_THALADRED_THE_DARKENER),
        Id(TkNpcs::NPC_LORD_SANGUINAR),
        Id(TkNpcs::NPC_MASTER_ENGINEER_TELONICUS),
    });
    reset |= ClearStrategyTargetIcon(
        bot, RtiTargetValue::crossIndex, { Id(TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN) });

    return reset;
}

// This is needed in the event of a wipe during Kael's Gravity Lapse phase.
bool TempestKeepClearStaleFallingFlagAction::Execute(Event /*event*/)
{
    bot->RemoveUnitMovementFlag(MOVEMENTFLAG_FALLING | MOVEMENTFLAG_FALLING_FAR);
    if (!bot->IsRooted())
        bot->SendMovementFlagUpdate();

    return true;
}

// Clear the flag only once the bot is back on the floor, or it would be cleared mid-descent.
bool TempestKeepClearStaleFallingFlagAction::isUseful()
{
    float const floorZ = bot->GetMapHeight(
        bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), true, MAX_FALL_DISTANCE);
    return floorZ > INVALID_HEIGHT && bot->GetPositionZ() - floorZ <= 1.0f;
}

bool TempestKeepAssignClassRolesAction::Execute(Event /*event*/)
{
    return UpdateTkClassRoles(botAI);
}

bool TempestKeepSetTremorTotemAction::Execute(Event /*event*/)
{
    constexpr uint32 tremorTotem = Id(TkSpells::SPELL_TREMOR_TOTEM);
    return botAI->CanCastSpell(tremorTotem, bot) && botAI->CastSpell(tremorTotem, bot);
}

bool TempestKeepSetTremorTotemAction::isUseful()
{
    return !AI_VALUE2(bool, "has totem", "tremor totem");
}

// Trash

bool CrimsonHandCenturionCastPolymorphAction::Execute(Event /*event*/)
{
    Unit* target = GetCenturionCastingArcaneFlurry(botAI);
    if (!target)
        return false;

    uint32 const polymorph = AI_VALUE2(uint32, "spell id", "polymorph");
    if (!IsInSpellReach(bot, target, polymorph))
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return botAI->CanCastSpell(polymorph, target) && botAI->CastSpell(polymorph, target);
}

bool BloodwarderMarshalRunAwayFromWhirlwindAction::Execute(Event /*event*/)
{
    Unit* marshal = GetMarshalCastingWhirlwind(botAI);
    if (!marshal)
        return false;

    float const currentDistance = bot->GetExactDist2d(marshal);
    if (currentDistance >= MARSHAL_WHIRLWIND_CLEARANCE)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveAway(marshal, MARSHAL_WHIRLWIND_CLEARANCE - currentDistance);
}

// Al'ar <Phoenix God>

bool AlarMisdirectBossToMainTankAction::Execute(Event /*event*/)
{
    Unit* alar = GetTkBoss(bot, TkBosses::DATA_ALAR);
    if (!alar)
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank)
        return false;

    return MisdirectToTank(botAI, alar, mainTank);
}

// The main tank takes Al'ar at platforms 0 and 2, and the first assist tank on 1 and 3. While one
// tanks it, the other waits at the platform Al'ar goes to next.
bool AlarBossTanksMoveBetweenPlatformsAction::Execute(Event event)
{
    Unit* alar = GetTkBoss(bot, TkBosses::DATA_ALAR);
    if (!alar)
        return false;

    if (AI_VALUE(Unit*, "current target") != alar)
        return Attack(alar);

    int8 const alarPlatformIndex = GetAlarPlatformIndex(alar);
    if (alarPlatformIndex == LOCATION_NONE)
        return false;

    int8 tankPlatformIndex;
    if (IsFirstAlarTank(bot))
    {
        tankPlatformIndex =
            (alarPlatformIndex == PLATFORM_0_IDX || alarPlatformIndex == PLATFORM_3_IDX) ?
            PLATFORM_0_IDX : PLATFORM_2_IDX;
    }
    else
    {
        tankPlatformIndex =
            (alarPlatformIndex == PLATFORM_0_IDX || alarPlatformIndex == PLATFORM_1_IDX) ?
            PLATFORM_1_IDX : PLATFORM_3_IDX;
    }

    Position const& target = ALAR_TANK_PLATFORM_POSITIONS[tankPlatformIndex];
    if (bot->GetExactDist2d(target) <= TK_ARRIVAL_DISTANCE)
    {
        if (alar->GetVictim() != bot)
            return botAI->DoSpecificAction("taunt spell", event, true);

        return false;
    }

    return MoveTo(
        MAP_TEMPEST_KEEP, target.GetPositionX(), target.GetPositionY(), target.GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool AlarBossTanksMoveBetweenPlatformsAction::isUseful()
{
    return IsFirstAlarTank(bot) || IsSecondAlarTank(bot);
}

bool AlarMeleeDpsMoveBetweenPlatformsAction::Execute(Event /*event*/)
{
    Unit* alar = GetTkBoss(bot, TkBosses::DATA_ALAR);
    if (!alar || alar->GetHealthPct() <= ALAR_MELEE_JUMP_DOWN_HEALTH_PCT)
        return false;

    int8 const platformIndex = GetAlarPlatformIndex(alar);
    if (platformIndex == LOCATION_NONE)
        return false;

    Position const& target = ALAR_MELEE_DPS_PLATFORM_POSITIONS[platformIndex];

    if (bot->GetExactDist2d(target) <= TK_ARRIVAL_DISTANCE)
        return false;

    return MoveTo(
        MAP_TEMPEST_KEEP, target.GetPositionX(), target.GetPositionY(), target.GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool AlarMeleeDpsMoveBetweenPlatformsAction::isUseful()
{
    return PlayerbotAI::IsMelee(bot) && !IsFirstAlarTank(bot) && !IsSecondAlarTank(bot) &&
        !IsPrimaryEmberTank(bot);
}

bool AlarRangedAndEmberTankMoveUnderPlatformsAction::Execute(Event /*event*/)
{
    // Ranged and the ember tank will jump down from the platforms. This should be needed only if
    // the player pulls Al'ar without having ranged and the ember tank set to "nc +stay" below.
    if (bot->GetPositionZ() > ALAR_PLATFORM_MIN_Z)
    {
        Position const ground = GetClosestGroundPosition(bot->GetPosition());
        return JumpTo(
            MAP_TEMPEST_KEEP, ground.GetPositionX(), ground.GetPositionY(), ground.GetPositionZ(),
            MovementPriority::MOVEMENT_COMBAT);
    }

    Unit* alar = GetTkBoss(bot, TkBosses::DATA_ALAR);
    if (!alar)
        return false;

    int8 const platformIndex = GetAlarPlatformIndex(alar);
    if (platformIndex == LOCATION_NONE)
        return false;

    Position const& position = ALAR_GROUND_POSITIONS[platformIndex];

    bool const isRanged = PlayerbotAI::IsRanged(bot);
    float distFromTarget = 0.0f;
    if (isRanged)
        distFromTarget = ALAR_RANGED_WAIT_RADIUS;
    else if (GetTkAdds(botAI, TkNpcs::NPC_EMBER_OF_ALAR).empty()) // Primary ember tank
        distFromTarget = ALAR_EMBER_TANK_WAIT_RADIUS;
    else
        return false;

    if (bot->GetExactDist2d(position) <= distFromTarget)
        return false;

    // Forced for ranged, so that running from an Ember can't turn them back as they move past it.
    // The ember tank's move stays at combat priority, so its Ember pick-up can replace it.
    MovementPriority const priority =
        isRanged ? MovementPriority::MOVEMENT_FORCED : MovementPriority::MOVEMENT_COMBAT;
    return MoveInside(
        MAP_TEMPEST_KEEP, position.GetPositionX(), position.GetPositionY(),
        position.GetPositionZ(), distFromTarget, priority);
}

bool AlarRangedAndEmberTankMoveUnderPlatformsAction::isUseful()
{
    return PlayerbotAI::IsRanged(bot) || IsPrimaryEmberTank(bot);
}

bool AlarAssistTanksPickUpEmbersAction::Execute(Event event)
{
    Unit* alar = GetTkBoss(bot, TkBosses::DATA_ALAR);
    if (!alar)
        return false;

    if (!IsAlarInPhase2(alar->GetInstanceId()))
        return HandlePhase1Embers(alar);

    return HandlePhase2Embers(alar, event);
}

// The second assist tank grabs Embers in phase 1. In phase 2, it and whichever of the main tank
// and first assist tank isn't on Al'ar each tank their own Ember.
bool AlarAssistTanksPickUpEmbersAction::isUseful()
{
    if (IsPrimaryEmberTank(bot))
        return true;

    return IsAlarInPhase2(bot->GetInstanceId()) && GetSecondaryEmberTank(bot) == bot;
}

bool AlarAssistTanksPickUpEmbersAction::HandlePhase1Embers(Unit* alar)
{
    std::vector<Unit*> const embers = GetTkAdds(botAI, TkNpcs::NPC_EMBER_OF_ALAR);
    if (embers.empty())
        return false;

    // Al'ar does not spawn an Ember on its first move to a platform after Flame Quills, so the
    // Embers recorded here are the only ones alive until its next move.
    TkInstanceState& state = TkState(bot->GetInstanceId());
    bool const isFlameQuills = IsAlarAtOrFlyingTo(alar, POINT_QUILL_OR_DIVE_IDX);
    if (isFlameQuills)
    {
        for (Unit* livingEmber : embers)
            state.alarFlameQuillsEmbers.insert(livingEmber->GetGUID());
    }

    Unit* ember = embers.front();
    if (AI_VALUE(Unit*, "current target") != ember)
        return Attack(ember);

    if (!bot->IsWithinMeleeRange(ember))
    {
        return MoveTo(
            MAP_TEMPEST_KEEP, ember->GetPositionX(), ember->GetPositionY(), ember->GetPositionZ(),
            false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
    }

    if (ember->GetVictim() != bot)
        return false;

    Position destination = ALAR_FLAME_QUILLS_EMBER_POSITION;
    if (!isFlameQuills)
    {
        int8 const platformIndex = GetAlarPlatformIndex(alar);
        if (platformIndex == LOCATION_NONE)
            return false;

        bool const isLeftover = state.alarFlameQuillsEmbers.contains(ember->GetGUID());
        destination = GetPhase1EmberPosition(platformIndex, isLeftover);
    }

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, destination, TK_ARRIVAL_DISTANCE, ember, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_TEMPEST_KEEP, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

// Only platforms 0 and 3 have a leftover position, because Al'ar always lands on one of them after
// Flame Quills.
Position AlarAssistTanksPickUpEmbersAction::GetPhase1EmberPosition(
    int8 platformIndex, bool isLeftover)
{
    if (isLeftover && platformIndex == PLATFORM_0_IDX)
        return ALAR_LEFTOVER_EMBER_PLATFORM_0;

    if (isLeftover && platformIndex == PLATFORM_3_IDX)
        return ALAR_LEFTOVER_EMBER_PLATFORM_3;

    // The usual position, toward the middle from the ground position under Al'ar's platform.
    Position const& position = ALAR_GROUND_POSITIONS[platformIndex];
    Position const& center = ALAR_POINT_MIDDLE;

    float const dx = center.GetPositionX() - position.GetPositionX();
    float const dy = center.GetPositionY() - position.GetPositionY();
    float const distToCenter = position.GetExactDist2d(center);

    float const targetX =
        position.GetPositionX() + (dx / distToCenter) * ALAR_EMBER_HOLD_DISTANCE;
    float const targetY =
        position.GetPositionY() + (dy / distToCenter) * ALAR_EMBER_HOLD_DISTANCE;

    return Position(targetX, targetY, position.GetPositionZ());
}

// In phase 2, each ember tank holds its own Ember away from the raid. Once its Ember dies, it
// attacks Al'ar instead, without taunting.
bool AlarAssistTanksPickUpEmbersAction::HandlePhase2Embers(Unit* alar, Event const& event)
{
    Unit* ember = GetAlarEmberForTank(botAI);
    if (!ember)
    {
        if (AI_VALUE(Unit*, "current target") == alar)
            return false;

        return Attack(alar);
    }

    if (AI_VALUE(Unit*, "current target") != ember)
        return Attack(ember);

    if (ember->GetVictim() != bot)
        return botAI->DoSpecificAction("taunt spell", event, true);

    // The Ember trails the tank on the raid's side, at the distance it stops chasing, so the tank
    // keeps the raid that much farther away than the Ember's clearance.
    float const safeDistance = EMBER_OF_ALAR_CLEARANCE + GetChaseStopDistance(bot, ember);
    if (!GetNearestNonTankPlayerInRadius(bot, safeDistance))
        return false;

    // MoveFromGroup measures edge to edge, while safeDistance is center to center.
    return MoveFromGroup(safeDistance - bot->GetCombatReach() - DEFAULT_COMBAT_REACH);
}

bool AlarAssignNonTankTargetAction::Execute(Event /*event*/)
{
    Unit* target = nullptr;
    if (PlayerbotAI::IsRanged(bot))
    {
        if (Unit* ember = GetTargetUnitPair(botAI, TkNpcs::NPC_EMBER_OF_ALAR).first)
        {
            Unit* victim = ember->GetVictim();
            Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
            if (victimPlayer && PlayerbotAI::IsTank(victimPlayer))
                target = ember;

            float const currentDistance = bot->GetExactDist2d(ember);
            if (victim != bot && currentDistance < EMBER_OF_ALAR_CLEARANCE)
            {
                bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
                return MoveAway(ember, EMBER_OF_ALAR_CLEARANCE - currentDistance);
            }
        }
    }

    if (!target)
        target = GetTkBoss(bot, TkBosses::DATA_ALAR);

    if (!target || AI_VALUE(Unit*, "current target") == target)
        return false;

    return Attack(target);
}

// During Flame Quills, everybody gets off the platforms. The Al'ar tanks go to the foot of the
// ramps, other tanks to the middle, melee DPS to the south of the room, and ranged near the middle.
bool AlarJumpFromPlatformAction::Execute(Event /*event*/)
{
    if (bot->GetPositionZ() > ALAR_PLATFORM_MIN_Z)
    {
        Position const ground = GetClosestGroundPosition(bot->GetPosition());
        return JumpTo(
            MAP_TEMPEST_KEEP, ground.GetPositionX(), ground.GetPositionY(), ground.GetPositionZ(),
            MovementPriority::MOVEMENT_FORCED);
    }

    if (IsFirstAlarTank(bot))
    {
        return MoveTo(
            MAP_TEMPEST_KEEP, ALAR_SW_RAMP_BASE.GetPositionX(), ALAR_SW_RAMP_BASE.GetPositionY(),
            ALAR_SW_RAMP_BASE.GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false);
    }

    if (IsSecondAlarTank(bot))
    {
        return MoveTo(
            MAP_TEMPEST_KEEP, ALAR_SE_RAMP_BASE.GetPositionX(), ALAR_SE_RAMP_BASE.GetPositionY(),
            ALAR_SE_RAMP_BASE.GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false);
    }

    if (PlayerbotAI::IsTank(bot))
    {
        return MoveTo(
            MAP_TEMPEST_KEEP, ALAR_POINT_MIDDLE.GetPositionX(), ALAR_POINT_MIDDLE.GetPositionY(),
            ALAR_POINT_MIDDLE.GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false);
    }

    if (PlayerbotAI::IsMelee(bot)) // Melee DPS
    {
        return MoveTo(
            MAP_TEMPEST_KEEP, ALAR_ROOM_S_CENTER.GetPositionX(), ALAR_ROOM_S_CENTER.GetPositionY(),
            ALAR_ROOM_S_CENTER.GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false);
    }

    // Ranged
    return MoveInside(
        MAP_TEMPEST_KEEP, ALAR_POINT_MIDDLE.GetPositionX(), ALAR_POINT_MIDDLE.GetPositionY(),
        ALAR_POINT_MIDDLE.GetPositionZ(), ALAR_FLAME_QUILLS_RANGED_RADIUS,
        MovementPriority::MOVEMENT_FORCED);
}

bool AlarMoveAwayFromRebirthAction::Execute(Event /*event*/)
{
    Unit* alar = GetTkBoss(bot, TkBosses::DATA_ALAR);
    if (!alar)
        return false;

    // Ranged and tanks move away only once Al'ar has faked its death.
    if (PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsTank(bot))
    {
        Creature* alarCreature = alar->ToCreature();
        if (!alarCreature || alarCreature->GetReactState() != REACT_PASSIVE)
            return false;
    }

    // On the other hand, melee DPS jump off at 5% health because TBC hates them.
    if (bot->GetPositionZ() > ALAR_PLATFORM_MIN_Z)
    {
        Position const ground = GetClosestGroundPosition(bot->GetPosition());
        return JumpTo(
            MAP_TEMPEST_KEEP, ground.GetPositionX(), ground.GetPositionY(), ground.GetPositionZ(),
            MovementPriority::MOVEMENT_FORCED);
    }

    // Al'ar stays at its platform for the first 8s of its fake death and is only then moved to the
    // middle for Rebirth, so move away from the middle, not Al'ar. The main tank waits closer than
    // everybody else, ready to pick up Al'ar.
    float const distance = bot->GetExactDist2d(ALAR_POINT_MIDDLE);
    float radius = ALAR_REBIRTH_CLEARANCE;
    if (IsFirstAlarTank(bot))
    {
        if (std::abs(distance - ALAR_REBIRTH_MAIN_TANK_RADIUS) <= ALAR_REBIRTH_MAIN_TANK_TOLERANCE)
            return false;

        radius = ALAR_REBIRTH_MAIN_TANK_RADIUS;
    }
    else if (distance >= ALAR_REBIRTH_CLEARANCE)
    {
        return false;
    }

    float const angle = ALAR_POINT_MIDDLE.GetAngle(bot);
    float const targetX = ALAR_POINT_MIDDLE.GetPositionX() + std::cos(angle) * radius;
    float const targetY = ALAR_POINT_MIDDLE.GetPositionY() + std::sin(angle) * radius;

    return MoveTo(
        MAP_TEMPEST_KEEP, targetX, targetY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);
}

bool AlarSwapTanksOnBossAction::Execute(Event event)
{
    Unit* alar = GetTkBoss(bot, TkBosses::DATA_ALAR);
    if (!alar)
        return false;

    if (AI_VALUE(Unit*, "current target") != alar)
        return Attack(alar);

    if (alar->GetVictim() == bot)
        return false;

    return botAI->DoSpecificAction("taunt spell", event, true);
}

bool AlarSwapTanksOnBossAction::isUseful()
{
    return (IsFirstAlarTank(bot) || IsSecondAlarTank(bot)) && GetSecondaryEmberTank(bot) != bot;
}

bool AlarAvoidFlamePatchesAndDiveBombsAction::Execute(Event /*event*/)
{
    Unit* alar = GetTkBoss(bot, TkBosses::DATA_ALAR);
    if (!alar)
        return false;

    // A tank that does not yet have aggro on its assigned target can move through Flame Patches.
    if (!IsTankWithoutAggro(alar) && AvoidFlamePatch())
        return true;

    return IsDiveBombSequence(alar) && HandleDiveBomb(alar);
}

// From Al'ar's flight to the dive point until its Rebirth (35369) after Dive Bomb finishes.
bool AlarAvoidFlamePatchesAndDiveBombsAction::IsDiveBombSequence(Unit* alar)
{
    return alar->HasAura(Id(TkSpells::SPELL_MODEL_INVISIBILITY)) ||
        alar->FindCurrentSpellBySpellId(Id(TkSpells::SPELL_REBIRTH_DIVE)) ||
        IsAlarAtOrFlyingTo(alar, POINT_QUILL_OR_DIVE_IDX);
}

// The tank's assigned target (Al'ar or an Ember) is not yet attacking it.
bool AlarAvoidFlamePatchesAndDiveBombsAction::IsTankWithoutAggro(Unit* alar)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* assignedTarget = nullptr;
    if (IsPrimaryEmberTank(bot) || GetSecondaryEmberTank(bot) == bot)
        assignedTarget = GetAlarEmberForTank(botAI);
    else if (IsFirstAlarTank(bot) || IsSecondAlarTank(bot))
        assignedTarget = alar;

    return assignedTarget && assignedTarget->GetVictim() != bot;
}

bool AlarAvoidFlamePatchesAndDiveBombsAction::AvoidFlamePatch()
{
    std::vector<Unit*> const flamePatches = GetTkAdds(botAI, TkNpcs::NPC_FLAME_PATCH);

    // Aim just past the clearance so arriving doesn't count as still being in the patch.
    constexpr float avoidRadius = FLAME_PATCH_CLEARANCE + 1.0f;

    for (Unit* flamePatch : flamePatches)
    {
        if (bot->GetExactDist2d(flamePatch) < FLAME_PATCH_CLEARANCE)
        {
            Position const safestPos = FindSafestNearbyPosition(flamePatches, avoidRadius);
            bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
            return MoveTo(
                MAP_TEMPEST_KEEP, safestPos.GetPositionX(), safestPos.GetPositionY(),
                safestPos.GetPositionZ(), false, false, false, false,
                MovementPriority::MOVEMENT_FORCED, true, false);
        }
    }

    return false;
}

// Al'ar puts a Flame Patch under a random player every 30s, and each lasts 2 minutes, so several
// can be down at once. The bot searches rings 2 to 30 yd out, 15° apart, for the nearest point
// clear of every patch that it can reach without crossing one, or else the nearest clear point.
Position AlarAvoidFlamePatchesAndDiveBombsAction::FindSafestNearbyPosition(
    std::vector<Unit*> const& flamePatches, float hazardRadius)
{
    constexpr float searchStep = M_PI / 12.0f;
    constexpr float minDistance = 2.0f;
    constexpr float distanceStep = 1.0f;
    constexpr uint8 numAngles = 24;
    constexpr uint8 numDistSteps = 28;

    Position const botPos = bot->GetPosition();
    Position fallback;
    bool haveFallback = false;

    for (uint8 i = 0; i <= numDistSteps; ++i)
    {
        float const distance = minDistance + i * distanceStep;
        for (uint8 j = 0; j < numAngles; ++j)
        {
            float const angle = j * searchStep;
            Position const testPos(
                botPos.GetPositionX() + distance * std::cos(angle),
                botPos.GetPositionY() + distance * std::sin(angle),
                botPos.GetPositionZ());

            auto const inPatch = [&](Unit* flamePatch)
            {
                return flamePatch->GetExactDist2d(
                    testPos.GetPositionX(), testPos.GetPositionY()) < hazardRadius;
            };

            if (std::ranges::any_of(flamePatches, inPatch))
                continue;

            if (IsPathSafe(botPos, testPos, flamePatches, hazardRadius))
                return testPos;

            if (!haveFallback)
            {
                fallback = testPos;
                haveFallback = true;
            }
        }
    }

    return haveFallback ? fallback : botPos;
}

// Checks 10 points along the straight line. A bot that starts inside a patch can still leave it, as
// long as no point is closer to the patch's center than where the bot started.
bool AlarAvoidFlamePatchesAndDiveBombsAction::IsPathSafe(
    Position const& start, Position const& end, std::vector<Unit*> const& flamePatches,
    float hazardRadius)
{
    constexpr uint8 numChecks = 10;
    float const dx = end.GetPositionX() - start.GetPositionX();
    float const dy = end.GetPositionY() - start.GetPositionY();

    for (uint8 i = 1; i <= numChecks; ++i)
    {
        float const ratio = static_cast<float>(i) / numChecks;
        float const checkX = start.GetPositionX() + dx * ratio;
        float const checkY = start.GetPositionY() + dy * ratio;

        for (Unit* flamePatch : flamePatches)
        {
            float const limit = std::min(flamePatch->GetExactDist2d(start), hazardRadius);
            if (flamePatch->GetExactDist2d(checkX, checkY) < limit)
                return false;
        }
    }

    return true;
}

bool AlarAvoidFlamePatchesAndDiveBombsAction::HandleDiveBomb(Unit* alar)
{
    // Al'ar turns invisible in the air 2s before Dive Bomb lands.
    bool const hasLanded = alar->HasAura(Id(TkSpells::SPELL_MODEL_INVISIBILITY)) &&
        GetAlarCurrentLocationIndex(alar) != POINT_QUILL_OR_DIVE_IDX;

    // After Dive Bomb lands and until Rebirth (35369) finishes, stay out of Rebirth around Al'ar.
    if (hasLanded || alar->FindCurrentSpellBySpellId(Id(TkSpells::SPELL_REBIRTH_DIVE)))
    {
        float const currentDistance = bot->GetExactDist2d(alar);
        if (currentDistance >= ALAR_REBIRTH_CLEARANCE)
            return false;

        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        return MoveAway(alar, ALAR_REBIRTH_CLEARANCE - currentDistance);
    }

    // Until Dive Bomb lands, spread out so that it hits only its target.
    Player* nearestPlayer = GetNearestPlayerInRadius(bot, DIVE_BOMB_CLEARANCE);
    if (!nearestPlayer)
        return false;

    float const currentDistance = bot->GetExactDist2d(nearestPlayer);
    return MoveAway(nearestPlayer, DIVE_BOMB_CLEARANCE - currentDistance);
}

// Bots don't act during their own casts, so the tracker can miss Rebirth's 2s cast. Al'ar is also
// passive from its fake death until 2s after Rebirth, so the end of the passive state also counts.
bool AlarManagePhaseTrackerAction::Execute(Event /*event*/)
{
    Unit* alar = GetTkBoss(bot, TkBosses::DATA_ALAR);
    if (!alar)
        return false;

    TkInstanceState& state = TkState(alar->GetInstanceId());
    bool const rebirthActive = alar->FindCurrentSpellBySpellId(Id(TkSpells::SPELL_REBIRTH_PHASE2));
    Creature* alarCreature = alar->ToCreature();
    bool const isPassive = alarCreature && alarCreature->GetReactState() == REACT_PASSIVE;

    bool const rebirthFinished = state.wasAlarCastingRebirth && !rebirthActive;
    bool const passiveEnded = state.wasAlarPassive && !isPassive;

    state.wasAlarCastingRebirth = rebirthActive;
    state.wasAlarPassive = isPassive;

    if (!rebirthFinished && !passiveEnded)
        return false;

    state.isAlarInPhase2 = true;
    return true;
}

// Void Reaver

bool VoidReaverTanksPositionBossAction::Execute(Event /*event*/)
{
    Unit* voidReaver = GetTkBoss(bot, TkBosses::DATA_VOID_REAVER);
    if (!voidReaver)
        return false;

    if (AI_VALUE(Unit*, "current target") != voidReaver)
        return Attack(voidReaver);

    if (voidReaver->GetVictim() != bot || !bot->IsWithinMeleeRange(voidReaver))
        return false;

    // Void Reaver keeps running at a victim that moves before he has stopped.
    if (voidReaver->isMoving())
        return false;

    Position const& position = VOID_REAVER_TANKING_POSITION;
    float const distToPosition = voidReaver->GetExactDist2d(position);
    if (distToPosition <= VOID_REAVER_BOSS_ARRIVAL_DISTANCE)
        return false;

    float const dragDistance = GetChaseStopDistance(bot, voidReaver) + VOID_REAVER_DRAG_MARGIN;
    float const ratio = dragDistance / distToPosition;
    float const bossX = voidReaver->GetPositionX();
    float const bossY = voidReaver->GetPositionY();
    Position const destination(
        bossX + (position.GetPositionX() - bossX) * ratio,
        bossY + (position.GetPositionY() - bossY) * ratio, bot->GetPositionZ());

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, destination, VOID_REAVER_DRAG_ARRIVAL_DISTANCE, voidReaver, moveX, moveY,
            backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_TEMPEST_KEEP, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool VoidReaverUseAggroDumpAbilityAction::Execute(Event /*event*/)
{
    // Invisibility is not included because bots do not use it properly (they do not wait 3s for the
    // full effect). Divine Shield, Ice Block, and Fade are not permanent aggro drops, but they
    // temporarily remove the bot as a target so that tanks can reacquire the boss.
    auto const castOnSelf = [this](uint32 spellId)
    {
        return botAI->CanCastSpell(spellId, bot) && botAI->CastSpell(spellId, bot);
    };

    switch (bot->getClass())
    {
        case CLASS_HUNTER:
            return castOnSelf(Id(TkSpells::SPELL_FEIGN_DEATH));
        case CLASS_MAGE:
            return castOnSelf(Id(TkSpells::SPELL_ICE_BLOCK));
        case CLASS_PALADIN:
            return castOnSelf(Id(TkSpells::SPELL_DIVINE_SHIELD));
        case CLASS_PRIEST:
            return castOnSelf(Id(TkSpells::SPELL_FADE));
        case CLASS_ROGUE:
            return castOnSelf(AI_VALUE2(uint32, "spell id", "vanish"));
        case CLASS_WARLOCK:
            return castOnSelf(Id(TkSpells::SPELL_SOULSHATTER));
        default:
            return false;
    }
}

bool VoidReaverRangedBackOffAndSpreadAction::Execute(Event /*event*/)
{
    Unit* voidReaver = GetTkBoss(bot, TkBosses::DATA_VOID_REAVER);
    if (!voidReaver)
        return false;

    float const minDistFromBoss =
        VOID_REAVER_RANGED_MIN_DISTANCE + voidReaver->GetCombatReach() + bot->GetCombatReach();
    constexpr uint32 minInterval = 0;
    if (bot->GetExactDist2d(voidReaver) < minDistFromBoss)
        return FleePosition(voidReaver->GetPosition(), minDistFromBoss, minInterval);

    if (voidReaver->GetHealthPct() > VOID_REAVER_BEGIN_SPREAD_HEALTH_PCT)
        return false;

    Player* nearestPlayer = GetNearestPlayerInRadius(bot, VOID_REAVER_RANGED_SPREAD_DISTANCE);
    return nearestPlayer &&
        FleePosition(nearestPlayer->GetPosition(), VOID_REAVER_RANGED_SPREAD_DISTANCE);
}

bool VoidReaverAvoidArcaneOrbAction::Execute(Event /*event*/)
{
    Unit* voidReaver = GetTkBoss(bot, TkBosses::DATA_VOID_REAVER);
    if (!voidReaver)
        return false;

    std::vector<Position> const activeOrbs = GetActiveArcaneOrbs(bot->GetInstanceId());
    if (!IsNearArcaneOrb(*bot, activeOrbs, ARCANE_ORB_CLEARANCE))
        return false;

    // Rings from 1 to 40 yd around the bot. The bot an orb was aimed at stands where it lands, so
    // the nearest clear position is about 22 yd away, and farther when orbs overlap.
    constexpr float searchStep = M_PI / 12.0f;
    constexpr float minSearchDist = 1.0f;
    constexpr float searchDistStep = 1.0f;
    // Ranged stay between their usual distances from Void Reaver, which are edge to edge and so are
    // converted to center distances. Melee stay in his melee range, so that an orb aimed at a
    // ranged bot behind them takes only a step, not a run out to the ranged.
    float minDistFromBoss = 0.0f;
    float maxDistFromBoss = bot->GetMeleeRange(voidReaver) - VOID_REAVER_MELEE_RANGE_INSET;
    if (PlayerbotAI::IsRanged(bot))
    {
        float const combatReaches = voidReaver->GetCombatReach() + bot->GetCombatReach();
        minDistFromBoss = VOID_REAVER_RANGED_MIN_DISTANCE + combatReaches;
        maxDistFromBoss = VOID_REAVER_RANGED_MAX_DISTANCE + combatReaches;
    }
    constexpr uint8 numAngles = 24;
    constexpr uint8 numDistSteps = 39;

    // The bot picks at random among the clear positions on the nearest ring that has any, so that
    // bots moving away from the same orb spread out.
    std::vector<Position> candidates;
    for (uint8 i = 0; i <= numDistSteps; ++i)
    {
        float const dist = minSearchDist + i * searchDistStep;
        for (uint8 j = 0; j < numAngles; ++j)
        {
            float const angle = j * searchStep;
            Position const candidate(
                bot->GetPositionX() + dist * std::cos(angle),
                bot->GetPositionY() + dist * std::sin(angle), bot->GetPositionZ());
            float const distFromBoss = voidReaver->GetExactDist2d(candidate);
            if (distFromBoss >= minDistFromBoss && distFromBoss <= maxDistFromBoss &&
                !IsNearArcaneOrb(candidate, activeOrbs, ARCANE_ORB_CLEARANCE))
            {
                candidates.push_back(candidate);
            }
        }

        if (!candidates.empty())
            break;
    }

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);

    if (!candidates.empty())
    {
        Position const& chosen = candidates[urand(0, candidates.size() - 1)];
        return MoveTo(
            MAP_TEMPEST_KEEP, chosen.GetPositionX(), chosen.GetPositionY(), chosen.GetPositionZ(),
            false, false, false, false, MovementPriority::MOVEMENT_FORCED, true, false);
    }

    // No position in range of Void Reaver is clear, so the bot moves away from the nearest orb.
    Position const& nearestOrb = *std::ranges::min_element(
        activeOrbs, [this](Position const& first, Position const& second)
        {
            return bot->GetExactDist2dSq(first) < bot->GetExactDist2dSq(second);
        });
    constexpr uint32 minInterval = 0;
    return FleePosition(nearestOrb, ARCANE_ORB_CLEARANCE, minInterval);
}

// High Astromancer Solarian

bool HighAstromancerSolarianMainTankPickUpBossAction::Execute(Event /*event*/)
{
    Unit* astromancer = GetTkBoss(bot, TkBosses::DATA_HIGH_ASTROMANCER_SOLARIAN);
    return astromancer && Attack(astromancer);
}

bool HighAstromancerSolarianMoveAwayFromGroupAction::Execute(Event /*event*/)
{
    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    // MoveFromGroup measures edge to edge, while the clearance is center to center.
    return MoveFromGroup(
        WRATH_OF_THE_ASTROMANCER_CLEARANCE - bot->GetCombatReach() - DEFAULT_COMBAT_REACH);
}

bool HighAstromancerSolarianMoveAwayFromGroupAction::isUseful()
{
    return GetNearestPlayerInRadius(bot, WRATH_OF_THE_ASTROMANCER_CLEARANCE);
}

bool HighAstromancerSolarianTargetSolariumPriestsAction::Execute(Event /*event*/)
{
    std::pair<Unit*, Unit*> const priestsPair =
        GetTargetUnitPair(botAI, TkNpcs::NPC_SOLARIUM_PRIEST);
    if (!priestsPair.first)
        return false;

    // Split melee into two groups, one on each Solarium Priest.
    Unit* targetPriest = AssignSolariumPriestsToMeleeBots(priestsPair, GetMeleeBots());
    if (!targetPriest)
        return false;

    return AI_VALUE(Unit*, "current target") != targetPriest && Attack(targetPriest);
}

std::vector<Player*> HighAstromancerSolarianTargetSolariumPriestsAction::GetMeleeBots()
{
    Group* group = bot->GetGroup();
    if (!group)
        return {};

    std::vector<Player*> meleeMembers;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || !bot->IsInMap(member) ||
            !GET_PLAYERBOT_AI(member))
        {
            continue;
        }

        if (PlayerbotAI::IsMelee(member) && !IsSolarianTank(member))
            meleeMembers.push_back(member);
    }

    return meleeMembers;
}

Unit* HighAstromancerSolarianTargetSolariumPriestsAction::AssignSolariumPriestsToMeleeBots(
    std::pair<Unit*, Unit*> const& priestsPair, std::vector<Player*> const& meleeMembers)
{
    auto const it = std::ranges::find(meleeMembers, bot);
    if (it == meleeMembers.end())
        return nullptr;

    size_t const totalMelee = meleeMembers.size();
    if (totalMelee == 1)
        return priestsPair.first;

    size_t const botIndex = std::distance(meleeMembers.begin(), it);
    return botIndex < totalMelee / 2 ? priestsPair.first : priestsPair.second;
}

// Kael'thas Sunstrider <Lord of the Blood Elves>

bool KaelthasSunstriderMoveToApproachWaitingPositionAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Position const position = GetScatteredWaitingPosition(
        bot, THALADRED_APPROACH_WAIT_POSITION, THALADRED_APPROACH_WAIT_RADIUS);
    float stepX;
    float stepY;
    if (!GetPathStepTowardPoint(
            bot, position, WAITING_POSITION_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_TEMPEST_KEEP, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

bool KaelthasSunstriderMoveToNextEnemyWaitingPositionAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    std::optional<NextEnemyWaitingPosition> const waitingPosition = GetNextEnemyWaitingPosition(
        botAI, GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER));
    if (!waitingPosition)
        return false;

    float stepX;
    float stepY;
    if (!GetPathStepTowardPoint(
            bot, waitingPosition->position, waitingPosition->arrivalDistance, PATH_STEP_DISTANCE,
            stepX, stepY))
    {
        return false;
    }

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_TEMPEST_KEEP, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

// The next enemy in phase 1 comes too soon to let a bot finish a channel first, but Kael's scene is
// long enough.
bool KaelthasSunstriderMoveToNextEnemyWaitingPositionAction::isUseful()
{
    return !bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) ||
        GetKaelthasNextEnemy(botAI, GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER)) !=
            KaelthasNextEnemy::Kaelthas;
}

bool KaelthasSunstriderMoveToRevivalWaitingPositionAction::Execute(Event /*event*/)
{
    Unit* thaladred = GetKaelthasAdvisor(bot, TkNpcs::NPC_THALADRED_THE_DARKENER);
    std::optional<Position> const position = GetThaladredRevivalWaitPosition(bot, thaladred);
    if (!position)
        return false;

    float stepX;
    float stepY;
    if (!GetPathStepTowardPoint(
            bot, *position, WAITING_POSITION_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    return MoveTo(
        MAP_TEMPEST_KEEP, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

// The bot lets a channel such as Evocation finish first. The wait is about 16s, long enough for it.
bool KaelthasSunstriderMoveToRevivalWaitingPositionAction::isUseful()
{
    return !bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
}

bool KaelthasSunstriderKiteThaladredAction::Execute(Event /*event*/)
{
    Unit* thaladred = GetKaelthasAdvisor(bot, TkNpcs::NPC_THALADRED_THE_DARKENER);
    if (!thaladred)
        return false;

    // Plan a new step only once the last one is done. Until then, ranged can cast instants.
    if (_lastStepMs && bot->isMoving())
    {
        float const stepMs = PATH_STEP_DISTANCE / bot->GetSpeed(MOVE_RUN) * IN_MILLISECONDS;
        if (GetMSTimeDiffToNow(*_lastStepMs) < stepMs)
            return false;
    }

    // Psychic Blow (36966) knocks Thaladred's target up to 39 yd straight away from him. If the bot
    // lands in range of Sanguinar's fear, it runs out of it even with Thaladred far behind. It
    // doesn't avoid Capernian (see CONFLAGRATION_HAZARD_RADIUS).
    std::optional<AdvisorHazard> const bellowingRoar = GetBellowingRoarHazard(bot);
    std::vector<AdvisorHazard> hazards;
    if (bellowingRoar)
        hazards.push_back(*bellowingRoar);

    bool const isInHazard = bellowingRoar &&
        bot->GetExactDist2d(bellowingRoar->position) < bellowingRoar->radius;

    float const currentDistance = bot->GetExactDist2d(thaladred);
    if (!isInHazard && currentDistance >= THALADRED_SILENCE_CLEARANCE)
        return false;

    std::optional<KiteStep> step = FindKiteStep(thaladred, hazards);

    // Getting away from Thaladred matters more than staying away from Sanguinar's fear, so the bot
    // accepts moving near Sanguinar if avoiding him would let Thaladred come within 12 yd.
    if (!hazards.empty() && (!step || step->closestDistance < THALADRED_KITE_SAFE_DISTANCE))
    {
        std::optional<KiteStep> const ignoringHazards = FindKiteStep(thaladred, {});
        if (ignoringHazards &&
            (!step || ignoringHazards->closestDistance > step->closestDistance + 1.0f))
        {
            step = ignoringHazards;
        }
    }

    if (!step)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    if (!MoveTo(
            MAP_TEMPEST_KEEP, step->position.GetPositionX(), step->position.GetPositionY(),
            step->position.GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false))
    {
        return false;
    }

    _lastAngle = step->angle;
    _lastStepMs = getMSTime();
    return true;
}

// Tries 16 directions and works out where the bot and Thaladred would be over 5s of running. The
// best direction keeps him farthest away, up to a safe distance, and then follows the kiting loop.
std::optional<KaelthasSunstriderKiteThaladredAction::KiteStep>
KaelthasSunstriderKiteThaladredAction::FindKiteStep(
    Unit* thaladred, std::vector<AdvisorHazard> const& hazards)
{
    constexpr float pi = static_cast<float>(M_PI);
    Position const& center = THALADRED_KITE_LOOP_CENTER;

    // Aim for a point on the loop a little ahead of the bot, in the direction away from Thaladred.
    constexpr float loopLeadAngle = 0.6f; // 15 yd along the loop
    float const botAngle = center.GetAngle(bot);
    float const fromThaladred = std::remainder(botAngle - center.GetAngle(thaladred), 2.0f * pi);
    float const aimAngle = botAngle + (fromThaladred >= 0.0f ? loopLeadAngle : -loopLeadAngle);
    float const loopAngle = bot->GetAngle(
        center.GetPositionX() + THALADRED_KITE_LOOP_RADIUS * std::cos(aimAngle),
        center.GetPositionY() + THALADRED_KITE_LOOP_RADIUS * std::sin(aimAngle));

    constexpr float timeStep = 0.25f;
    constexpr uint8 timeSteps = 20; // 5s
    constexpr float maxRunDistance = 35.0f; // 5s at a player's run speed
    float const botStep = bot->GetSpeed(MOVE_RUN) * timeStep;
    float const thaladredStep = thaladred->GetSpeed(MOVE_RUN) * timeStep;
    float const startDistance = bot->GetExactDist2d(thaladred);
    // Another direction has to keep Thaladred this much farther away for the bot to turn from the
    // way it is running. Otherwise, a bot against a wall could turn back and forth in place.
    constexpr float turnMargin = 2.0f;
    constexpr uint32 headingMemoryMs = 2 * IN_MILLISECONDS;
    bool const hasLastAngle =
        _lastStepMs && GetMSTimeDiffToNow(*_lastStepMs) < headingMemoryMs;

    std::optional<KiteStep> best;
    std::pair<float, float> bestScore;
    constexpr uint8 numAngles = 16;
    constexpr float angleStep = 2.0f * pi / numAngles;
    for (uint8 i = 0; i < numAngles; ++i)
    {
        float const angle = i * angleStep;
        float runLeft = GetClearRunDistance(bot, angle, maxRunDistance, hazards);
        if (runLeft < PATH_STEP_DISTANCE)
            continue;

        float botX = bot->GetPositionX();
        float botY = bot->GetPositionY();
        float thaladredX = thaladred->GetPositionX();
        float thaladredY = thaladred->GetPositionY();
        float distance = startDistance;
        float closestDistance = startDistance;
        for (uint8 step = 0; step < timeSteps; ++step)
        {
            float const botMove = std::min(botStep, runLeft);
            runLeft -= botMove;
            botX += botMove * std::cos(angle);
            botY += botMove * std::sin(angle);

            distance = std::hypot(botX - thaladredX, botY - thaladredY);
            if (distance > thaladredStep)
            {
                thaladredX += (botX - thaladredX) / distance * thaladredStep;
                thaladredY += (botY - thaladredY) / distance * thaladredStep;
                distance -= thaladredStep;
            }
            closestDistance = std::min(closestDistance, distance);
        }

        bool const isCurrentDirection = hasLastAngle &&
            std::abs(std::remainder(angle - _lastAngle, 2.0f * pi)) < angleStep / 2.0f;
        float const bonus = isCurrentDirection ? turnMargin : 0.0f;
        std::pair<float, float> const score = {
            std::min(closestDistance + bonus, THALADRED_KITE_SAFE_DISTANCE),
            -std::abs(std::remainder(angle - loopAngle, 2.0f * pi)) };
        if (best && score <= bestScore)
            continue;

        float stepX;
        float stepY;
        float stepZ;
        if (CanTakeStepTowards(
                bot, bot->GetPositionX() + PATH_STEP_DISTANCE * std::cos(angle),
                bot->GetPositionY() + PATH_STEP_DISTANCE * std::sin(angle), PATH_STEP_DISTANCE,
                stepX, stepY, stepZ))
        {
            best = { Position(stepX, stepY, stepZ), angle, closestDistance };
            bestScore = score;
        }
    }

    return best;
}

bool KaelthasSunstriderUseSpeedBoostAction::Execute(Event /*event*/)
{
    auto const castOnSelf = [this](uint32 spellId)
    {
        return botAI->CanCastSpell(spellId, bot) && botAI->CastSpell(spellId, bot);
    };

    switch (bot->getClass())
    {
        case CLASS_DRUID:
            return castOnSelf(AI_VALUE2(uint32, "spell id", "dash"));
        case CLASS_ROGUE:
            return castOnSelf(AI_VALUE2(uint32, "spell id", "sprint"));
        case CLASS_SHAMAN:
        {
            constexpr uint32 spiritWalk = Id(TkSpells::SPELL_SPIRIT_WALK);
            if (bot->HasAura(spiritWalk))
                return false;

            // The wolves cast Spirit Walk, which speeds up the shaman too.
            for (Unit* unit : bot->m_Controlled)
            {
                if (unit->GetEntry() == NPC_FERAL_SPIRIT && unit->IsAlive() &&
                    unit->CastSpell(unit, spiritWalk) == SPELL_CAST_OK)
                {
                    return true;
                }
            }

            return false;
        }
        default:
            return false;
    }
}

// If the bot is between Thaladred and the player he is chasing, it steps aside to let him go by,
// because running straight away would only keep it in front of him. Otherwise, it moves
// straight away from him.
bool KaelthasSunstriderRangedMoveAwayFromThaladredAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* thaladred = GetKaelthasAdvisor(bot, TkNpcs::NPC_THALADRED_THE_DARKENER);
    if (!thaladred)
        return false;

    std::vector<AdvisorHazard> const hazards = GetAdvisorHazards(bot);
    constexpr float pi = static_cast<float>(M_PI);
    float const awayAngle = thaladred->GetAngle(bot);
    float preferredAngle = awayAngle;
    Unit* victim = thaladred->GetVictim();
    if (victim && !thaladred->IsWithinMeleeRange(victim))
    {
        float const pathAngle = thaladred->GetAngle(victim);
        float const offPathAngle = std::remainder(awayAngle - pathAngle, 2.0f * pi);
        // Not a full 90°, or a bot right in front of him would briefly end up closer.
        constexpr float sidestepAngle = pi * 5.0f / 12.0f; // 75°
        if (std::abs(offPathAngle) < pi / 2.0f)
            preferredAngle = pathAngle + (offPathAngle >= 0.0f ? sidestepAngle : -sidestepAngle);
    }

    // Getting out of Thaladred's way matters more than staying away from Capernian and Sanguinar,
    // so the bot goes near them if every other way is blocked.
    std::optional<Position> step = FindStep(preferredAngle, awayAngle, hazards);
    if (!step && !hazards.empty())
        step = FindStep(preferredAngle, awayAngle, {});

    if (!step)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_TEMPEST_KEEP, step->GetPositionX(), step->GetPositionY(), step->GetPositionZ(), false,
        false, false, false, priority, true, false);
}

// Tries directions in 22.5° steps out from the preferred one, but none that takes the bot closer
// to Thaladred, and returns the first step it can take.
std::optional<Position> KaelthasSunstriderRangedMoveAwayFromThaladredAction::FindStep(
    float preferredAngle, float awayAngle, std::vector<AdvisorHazard> const& hazards)
{
    constexpr float pi = static_cast<float>(M_PI);
    constexpr float angleStep = pi / 8.0f;
    for (float const turn : { 0.0f, 1.0f, -1.0f, 2.0f, -2.0f, 3.0f, -3.0f, 4.0f, -4.0f })
    {
        float const angle = preferredAngle + turn * angleStep;
        if (std::abs(std::remainder(angle - awayAngle, 2.0f * pi)) > pi / 2.0f)
            continue;

        // A step stops more than 0.5 yd short only when it runs into a wall, a doorway, or an
        // advisor hazard. The 0.5 yd allows for rounding, which can make even a clear step measure
        // slightly short.
        if (GetClearRunDistance(bot, angle, PATH_STEP_DISTANCE, hazards) <
            PATH_STEP_DISTANCE - 0.5f)
        {
            continue;
        }

        float stepX;
        float stepY;
        float stepZ;
        if (CanTakeStepTowards(
                bot, bot->GetPositionX() + PATH_STEP_DISTANCE * std::cos(angle),
                bot->GetPositionY() + PATH_STEP_DISTANCE * std::sin(angle), PATH_STEP_DISTANCE,
                stepX, stepY, stepZ))
        {
            return Position(stepX, stepY, stepZ);
        }
    }

    return std::nullopt;
}

bool KaelthasSunstriderMeleeTanksPositionAdvisorsAction::Execute(Event /*event*/)
{
    Unit* advisor = nullptr;
    Position position;
    if (IsKaelthasTank(bot))
    {
        advisor = GetKaelthasAdvisor(bot, TkNpcs::NPC_LORD_SANGUINAR);
        position = SANGUINAR_TANK_POSITION;
        if (advisor && advisor->GetPositionY() > SANGUINAR_TANK_POSITION.GetPositionY())
            position = SANGUINAR_TURN_POSITION;
    }
    else
    {
        advisor = GetKaelthasAdvisor(bot, TkNpcs::NPC_MASTER_ENGINEER_TELONICUS);
        position = TELONICUS_TANK_POSITION;
        if (advisor && advisor->GetPositionY() > TELONICUS_TANK_POSITION.GetPositionY())
            position = TELONICUS_TURN_POSITION;
    }

    if (!advisor)
        return false;

    if (AI_VALUE(Unit*, "current target") != advisor)
        return Attack(advisor);

    if (advisor->GetVictim() != bot || !bot->IsWithinMeleeRange(advisor))
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, position, TK_ARRIVAL_DISTANCE, advisor, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_TEMPEST_KEEP, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool KaelthasSunstriderWarlockTankPositionCapernianAction::Execute(Event /*event*/)
{
    Unit* capernian = GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN);
    if (!capernian)
        return false;

    uint32 const searingPain = AI_VALUE2(uint32, "spell id", "searing pain");

    if (AI_VALUE(Unit*, "current target") != capernian &&
        IsInSpellReach(bot, capernian, searingPain) &&
        botAI->CanCastSpell(searingPain, capernian) && botAI->CastSpell(searingPain, capernian))
    {
        return true;
    }

    float const currentDistance = bot->GetExactDist2d(capernian);
    if (currentDistance <= ARCANE_BURST_TARGET_RANGE &&
        MoveAway(capernian, ARCANE_BURST_TARGET_CLEARANCE - currentDistance))
    {
        return true;
    }

    if (bot->GetPowerPct(POWER_MANA) < CAPERNIAN_LIFE_TAP_MANA_PCT &&
        bot->GetHealthPct() > CAPERNIAN_LIFE_TAP_HEALTH_PCT &&
        botAI->CanCastSpell("life tap", bot) && botAI->CastSpell("life tap", bot))
    {
        return true;
    }

    return IsInSpellReach(bot, capernian, searingPain) &&
        botAI->CanCastSpell(searingPain, capernian) && botAI->CastSpell(searingPain, capernian);
}

bool KaelthasSunstriderSpreadAndMoveAwayFromCapernianAction::Execute(Event /*event*/)
{
    Unit* capernian = GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN);
    if (!capernian)
        return false;

    if (PlayerbotAI::IsMelee(bot))
        return MeleeStayBackFromCapernian(capernian);

    if (capernian->GetVictim() == bot)
        return false;

    Unit* kaelthas = GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER);
    if (!kaelthas)
        return false;

    return RangedBotsDisperse(GetKaelthasTkPhase(kaelthas), capernian);
}

bool KaelthasSunstriderSpreadAndMoveAwayFromCapernianAction::RangedBotsDisperse(
    uint32 phase, Unit* capernian)
{
    if (phase != PHASE_SINGLE_ADVISOR)
    {
        Player* nearestPlayer = GetNearestPlayerInRadius(bot, CONFLAGRATION_SPLASH_CLEARANCE);
        if (!nearestPlayer)
            return false;

        return FleePosition(nearestPlayer->GetPosition(), CONFLAGRATION_SPLASH_CLEARANCE);
    }

    std::optional<Position> const position =
        GetCapernianArcPosition(bot, capernian->GetPosition());
    if (!position)
        return false;

    float targetX = position->GetPositionX();
    float targetY = position->GetPositionY();
    float targetZ = bot->GetPositionZ();

    if (bot->GetExactDist2d(targetX, targetY) <= CAPERNIAN_ARC_ARRIVAL_DISTANCE)
        return false;

    if (!bot->GetMap()->CheckCollisionAndGetValidCoords(
            bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
            targetX, targetY, targetZ))
    {
        return false;
    }

    // CheckCollisionAndGetValidCoords shortens a move that meets a wall. A bot already at that wall
    // has nowhere to go and shouldn't break its channel trying.
    if (bot->GetExactDist2d(targetX, targetY) <= CAPERNIAN_ARC_ARRIVAL_DISTANCE)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_TEMPEST_KEEP, targetX, targetY, targetZ, false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool KaelthasSunstriderSpreadAndMoveAwayFromCapernianAction::MeleeStayBackFromCapernian(
    Unit* capernian)
{
    float const currentDistance = bot->GetExactDist2d(capernian);
    if (currentDistance >= CAPERNIAN_MELEE_CLEARANCE)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveAway(capernian, CAPERNIAN_MELEE_DISTANCE - currentDistance);
}

bool KaelthasSunstriderHandleAdvisorRolesInPhase3Action::Execute(Event /*event*/)
{
    if (PlayerbotAI::IsHeal(bot))
        return PositionHealer();

    Position position;
    float arrivalDistance = TK_ARRIVAL_DISTANCE;
    if (IsCapernianTank(bot))
    {
        Unit* capernian = GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN);
        if (!capernian)
            return false;

        position = GetPositionAround(
            bot, capernian->GetPosition(), CAPERNIAN_TANK_WAIT_ANGLE, CAPERNIAN_TANK_WAIT_DISTANCE);
        arrivalDistance = CAPERNIAN_ARC_ARRIVAL_DISTANCE;
    }
    else
    {
        TkNpcs const advisorEntry = IsKaelthasTank(bot) ?
            TkNpcs::NPC_LORD_SANGUINAR : TkNpcs::NPC_MASTER_ENGINEER_TELONICUS;
        Unit* advisor = GetKaelthasAdvisor(bot, advisorEntry);
        if (!advisor)
            return false;

        position = GetAdvisorTankWaitingPosition(bot, advisor->GetPosition());
    }

    if (bot->GetExactDist2d(position) <= arrivalDistance)
        return false;

    return MoveTo(
        MAP_TEMPEST_KEEP, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}

// The healer's first job is to stay in range and line of sight of its tank. It stays away from
// Conflagration and Sanguinar's fear only if it can still reach the tank from there.
bool KaelthasSunstriderHandleAdvisorRolesInPhase3Action::PositionHealer()
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Player* tank = GetHealerAssignedTank(bot);
    if (!tank || !bot->IsInMap(tank))
        return false;

    float stepX;
    float stepY;
    bool const inSight = bot->IsWithinLOSInMap(tank);
    if (!inSight || bot->GetExactDist2d(tank) > ADVISOR_HEALER_MAX_DISTANCE)
    {
        // With no line of sight, keep going until the tank comes into view.
        float const stopDistance = inSight ? ADVISOR_HEALER_DISTANCE : TK_ARRIVAL_DISTANCE;
        if (!GetPathStepTowardUnit(bot, tank, stopDistance, PATH_STEP_DISTANCE, stepX, stepY))
            return false;
    }
    else
    {
        // The healer moves to the edge of a hazard but can stop slightly short, so it doesn't move
        // again unless it's more than 1 yd inside.
        auto const isInHazard = [this](AdvisorHazard const& hazard)
        {
            return bot->GetExactDist2d(hazard.position) < hazard.radius - 1.0f;
        };

        std::vector<AdvisorHazard> hazards = GetAdvisorHazards(bot);
        // Capernian's tank gets Conflagration too, so its healer shouldn't stand next to it.
        if (tank == GetCapernianTank(bot))
            hazards.push_back({ tank->GetPosition(), CONFLAGRATION_CLEARANCE });

        if (std::ranges::none_of(hazards, isInHazard))
            return false;

        std::optional<Position> destination = FindPositionOutsideHazards(hazards, tank);
        if (!destination)
        {
            // If the healer can't avoid both fear and Conflagration, it avoids only fear (see
            // CONFLAGRATION_HAZARD_RADIUS). It could be feared into Conflagration range anyway.
            std::optional<AdvisorHazard> const bellowingRoar = GetBellowingRoarHazard(bot);
            if (!bellowingRoar || !isInHazard(*bellowingRoar))
                return false;

            destination = FindPositionOutsideHazards({ *bellowingRoar }, tank);
        }

        constexpr float arrivalDistance = 0.5f;
        if (!destination || !GetPathStepTowardPoint(
                bot, *destination, arrivalDistance, PATH_STEP_DISTANCE, stepX, stepY))
        {
            return false;
        }

        // Don't step out of reach of the tank, or the healer would just go right back.
        if (!IsInReachOfTank({ stepX, stepY, bot->GetPositionZ() }, tank))
            return false;
    }

    return MoveTo(
        MAP_TEMPEST_KEEP, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

bool KaelthasSunstriderHandleAdvisorRolesInPhase3Action::IsInReachOfTank(
    Position const& position, Player* tank)
{
    return tank->GetExactDist2d(position) <= ADVISOR_HEALER_MAX_DISTANCE &&
        tank->IsWithinLOS(
            position.GetPositionX(), position.GetPositionY(), position.GetPositionZ());
}

// Checks points around the edge of each hazard and returns the nearest one that is outside every
// hazard and still in reach of the tank.
std::optional<Position>
KaelthasSunstriderHandleAdvisorRolesInPhase3Action::FindPositionOutsideHazards(
    std::vector<AdvisorHazard> const& hazards, Player* tank)
{
    constexpr float angleStep = M_PI / 60.0f; // 3°, about 2 yd along the largest edge
    constexpr uint8 angleCount = 120;
    constexpr float tolerance = 0.1f;

    std::optional<Position> nearest;
    float nearestDistance = std::numeric_limits<float>::max();
    for (AdvisorHazard const& hazard : hazards)
    {
        for (uint8 i = 0; i < angleCount; ++i)
        {
            float const angle = i * angleStep;
            float const x = hazard.position.GetPositionX() + hazard.radius * std::cos(angle);
            float const y = hazard.position.GetPositionY() + hazard.radius * std::sin(angle);
            float const distance = bot->GetExactDist2d(x, y);
            if (distance >= nearestDistance || GetKaelthasDoorDepth(x, y) > 0.0f)
                continue;

            bool const isClear = std::ranges::all_of(hazards, [x, y](AdvisorHazard const& other)
            {
                return other.position.GetExactDist2d(x, y) >= other.radius - tolerance;
            });

            if (!isClear)
                continue;

            float const z = bot->GetMapWaterOrGroundLevel(x, y, bot->GetPositionZ());
            if (z <= INVALID_HEIGHT)
                continue;

            // Skip any position that the bot can't see so that it doesn't run behind the statue.
            Position const candidate(x, y, z);
            if (!IsInReachOfTank(candidate, tank) || !bot->IsWithinLOS(x, y, z))
                continue;

            nearestDistance = distance;
            nearest = candidate;
        }
    }

    return nearest;
}

bool KaelthasSunstriderHealAssignedTankAction::Execute(Event /*event*/)
{
    Player* tank = GetHealerAssignedTank(bot);
    if (!tank)
        return false;

    auto const castHeal = [&](char const* name)
    {
        uint32 const spellId = AI_VALUE2(uint32, "spell id", name);
        return IsInSpellReach(bot, tank, spellId) && botAI->CanCastSpell(spellId, tank) &&
            botAI->CastSpell(spellId, tank);
    };

    // Each class uses its main single-target heal with a cast time. Druids use Regrowth because
    // they don't get Nourish until level 80. They don't use Healing Touch because it sucks.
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

bool KaelthasSunstriderAssignAdvisorDpsPriorityAction::Execute(Event /*event*/)
{
    Unit* kaelthas = GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER);
    if (!kaelthas)
        return false;

    // Select a target without attacking while the DPS hold is active.
    bool const isDpsHeld = IsKaelthasAdvisorDpsHoldActive(botAI, kaelthas);

    // Advisors who outlive phase 3 keep the same priority in the final phase, ahead of Kael.
    bool const isPhase1 = GetKaelthasTkPhase(kaelthas) == PHASE_SINGLE_ADVISOR;
    bool const isActiveCapernianTank = !isPhase1 && IsCapernianTank(bot) &&
        IsAdvisorActive(GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN));

    Unit* target = nullptr;
    // Target priority 1: Thaladred, except for Capernian's tank in phase 3 until she is dead.
    if (!isActiveCapernianTank)
    {
        Unit* thaladred = GetKaelthasAdvisor(bot, TkNpcs::NPC_THALADRED_THE_DARKENER);
        if (IsAdvisorActive(thaladred))
        {
            target = thaladred;
            if (!isPhase1 && MarkTargetWithSkull(bot, thaladred))
                return true;
        }
    }
    // Target priority 2: Capernian for ranged only. In phase 3, the debuff hunter leaves her last.
    bool const isDebuffHunterBusy = !isPhase1 && IsSanguinarDebuffHunter(bot) &&
        (IsAdvisorActive(GetKaelthasAdvisor(bot, TkNpcs::NPC_LORD_SANGUINAR)) ||
         IsAdvisorActive(GetKaelthasAdvisor(bot, TkNpcs::NPC_MASTER_ENGINEER_TELONICUS)));
    if (!target && PlayerbotAI::IsRanged(bot) && !isDebuffHunterBusy)
    {
        Unit* capernian = GetKaelthasAdvisor(bot, TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN);
        if (IsAdvisorActive(capernian))
        {
            target = capernian;
            if (!isPhase1 && MarkTargetWithCross(bot, capernian))
                return true;
        }
    }
    // Target priority 3: Sanguinar (the debuff hunter and melee go here after Thaladred).
    if (!target)
    {
        Unit* sanguinar = GetKaelthasAdvisor(bot, TkNpcs::NPC_LORD_SANGUINAR);
        if (IsAdvisorActive(sanguinar))
        {
            target = sanguinar;
            if (!isPhase1 && MarkTargetWithSkull(bot, sanguinar))
                return true;
        }
    }
    // Target priority 4: Telonicus. Null unless he is the target, for the melee position below.
    Unit* telonicus = nullptr;
    if (!target)
    {
        telonicus = GetKaelthasAdvisor(bot, TkNpcs::NPC_MASTER_ENGINEER_TELONICUS);
        if (IsAdvisorActive(telonicus))
        {
            target = telonicus;
            if (!isPhase1 && MarkTargetWithSkull(bot, telonicus))
                return true;
        }
    }

    if (!target)
        return false;

    if (AI_VALUE(Unit*, "current target") != target)
        return isDpsHeld ? SelectTarget(botAI, target) : Attack(target);

    if (isDpsHeld || target != telonicus || telonicus->GetVictim() == bot)
        return false;

    return MeleeDpsPositionOutsideBombRange(telonicus);
}

// Melee DPS stand just inside melee range behind Telonicus, as far as they can get from the Bombs
// he throws at his victim. They take the nearest position within 75° of directly behind him, so
// that they don't run past his tank and through the Bombs to get there.
bool KaelthasSunstriderAssignAdvisorDpsPriorityAction::MeleeDpsPositionOutsideBombRange(
    Unit* telonicus)
{
    if (!PlayerbotAI::IsMelee(bot) || !PlayerbotAI::IsDps(bot))
        return false;

    constexpr float pi = static_cast<float>(M_PI);
    constexpr float maxAngleFromBehind = 5.0f * pi / 12.0f; // 75°
    float const behindAngle = telonicus->GetOrientation() + pi;
    float const angleFromBehind =
        std::remainder(telonicus->GetAngle(bot) - behindAngle, 2.0f * pi);
    float const targetAngle =
        behindAngle + std::clamp(angleFromBehind, -maxAngleFromBehind, maxAngleFromBehind);

    // The arrival distance has to be less than the inset, or the bot could stop out of melee range.
    constexpr float meleeRangeInset = 0.5f;
    constexpr float arrivalDistance = 0.25f;
    float const desiredDist = bot->GetMeleeRange(telonicus) - meleeRangeInset;
    float const targetX = telonicus->GetPositionX() + desiredDist * std::cos(targetAngle);
    float const targetY = telonicus->GetPositionY() + desiredDist * std::sin(targetAngle);
    if (bot->GetExactDist2d(targetX, targetY) <= arrivalDistance)
        return false;

    return MoveTo(
        MAP_TEMPEST_KEEP, targetX, targetY, telonicus->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);
}

// The timer resets as soon as an advisor falls. If it were to reset when the next one activates,
// this bot could be in the middle of a cast and not get to it before the advisor takes damage.
bool KaelthasSunstriderManageAdvisorDpsTimerAction::Execute(Event /*event*/)
{
    static constexpr std::array advisors = {
        TkNpcs::NPC_GRAND_ASTROMANCER_CAPERNIAN, TkNpcs::NPC_MASTER_ENGINEER_TELONICUS,
        TkNpcs::NPC_LORD_SANGUINAR, };

    bool isAdvisorFound = false;
    bool isActiveAdvisorDamaged = false;
    for (TkNpcs const advisorEntry : advisors)
    {
        Unit* advisor = GetKaelthasAdvisor(bot, advisorEntry);
        if (!advisor)
            continue;

        isAdvisorFound = true;
        if (IsAdvisorActive(advisor) && advisor->GetHealth() < advisor->GetMaxHealth())
        {
            isActiveAdvisorDamaged = true;
            break;
        }
    }

    if (!isAdvisorFound)
        return false;

    std::optional<uint32>& holdStartMs = TkState(bot->GetInstanceId()).advisorDpsHoldStartMs;
    if (isActiveAdvisorDamaged)
        return EmplaceIfUnset(holdStartMs, getMSTime());

    holdStartMs.reset();
    return false;
}

bool KaelthasSunstriderAssignLegendaryWeaponDpsPriorityAction::Execute(Event /*event*/)
{
    Unit* axe = GetLegendaryWeapon(botAI, Id(TkNpcs::NPC_DEVASTATION));

    bool const isTank = PlayerbotAI::IsTank(bot);
    bool const isRanged = PlayerbotAI::IsRanged(bot);
    bool const isMeleeDps = PlayerbotAI::IsMelee(bot) && PlayerbotAI::IsDps(bot);

    bool const didAvoidDevastation = axe && HandleDevastationAvoidance(axe, isTank);
    if (isTank)
        return didAvoidDevastation;

    // Melee DPS have to stand near a weapon to hit it, so any weapon too close to the axe is
    // skipped for now.
    auto const isTooCloseToAxe = [&](Unit* candidate)
    {
        return isMeleeDps && axe && candidate->GetExactDist2d(axe) <= DEVASTATION_CLEARANCE;
    };

    // Melee DPS leave the axe to ranged DPS. Once the staff, mace, and bow are dead, ranged DPS
    // mark the axe with a cross, and melee DPS mark the next weapon alive with a skull.
    Unit* target = nullptr;
    bool markClaimed = false;
    bool skippedForAxe = false;
    for (LegendaryWeapon const& weapon : LEGENDARY_WEAPONS)
    {
        bool const isAxe = weapon.npc == TkNpcs::NPC_DEVASTATION;
        if (isAxe && !isRanged)
            continue;

        Unit* candidate = GetLegendaryWeapon(botAI, Id(weapon.npc));
        if (!candidate)
            continue;

        if (!markClaimed)
        {
            markClaimed = true;
            if (isAxe ? MarkTargetWithCross(bot, candidate) : MarkTargetWithSkull(bot, candidate))
                return true;
        }

        if (isTooCloseToAxe(candidate))
        {
            skippedForAxe = true;
            continue;
        }

        target = candidate;
        break;
    }

    if (!target)
    {
        if (!skippedForAxe)
            return didAvoidDevastation;

        // If every weapon still standing is inside the axe's reach, then melee should hold and
        // attack nothing rather than end up in Whirlwind range. In the transition, they can loot
        // in the meantime.
        StandDown(botAI);
        Unit* kaelthas = GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER);
        return didAvoidDevastation || GetKaelthasTkPhase(kaelthas) != PHASE_TRANSITION;
    }

    return didAvoidDevastation || (AI_VALUE(Unit*, "current target") != target && Attack(target));
}

// Everybody stays clear of the axe, except tanks not holding the mace, dagger, or sword. Tanks
// drag the weapon they hold clear of the axe so that melee can attack it. The shield is left out
// to keep assist tanks' choices simple, because it comes last in the kill order, when the axe is
// very likely dead.
bool KaelthasSunstriderAssignLegendaryWeaponDpsPriorityAction::HandleDevastationAvoidance(
    Unit* axe, bool isTank)
{
    Unit* heldWeapon = nullptr;
    if (isTank)
    {
        for (TkNpcs const entry :
             { TkNpcs::NPC_COSMIC_INFUSER, TkNpcs::NPC_INFINITY_BLADES, TkNpcs::NPC_WARP_SLICER })
        {
            Unit* weapon = GetLegendaryWeapon(botAI, Id(entry));
            if (weapon && weapon->GetVictim() == bot)
            {
                heldWeapon = weapon;
                break;
            }
        }
    }

    if (isTank && !heldWeapon)
        return false;

    float safeDistance = DEVASTATION_CLEARANCE;
    if (heldWeapon)
    {
        constexpr float margin = 1.5f;
        safeDistance += GetChaseStopDistance(bot, heldWeapon) + margin;
    }

    float const currentDistance = bot->GetExactDist2d(axe);
    return currentDistance < safeDistance && MoveAway(axe, safeDistance - currentDistance);
}

bool KaelthasSunstriderMoveDevastationAwayAction::Execute(Event /*event*/)
{
    Unit* axe = GetLegendaryWeapon(botAI, Id(TkNpcs::NPC_DEVASTATION));
    if (!axe)
        return false;

    if (AI_VALUE(Unit*, "current target") != axe)
        return Attack(axe);

    if (MarkTargetWithCross(bot, axe))
        return true;

    if (axe->GetVictim() != bot || !bot->IsWithinMeleeRange(axe))
        return false;

    Unit* bow = GetLegendaryWeapon(botAI, Id(TkNpcs::NPC_NETHERSTRAND_LONGBOW));

    float const leadDistance = GetChaseStopDistance(bot, axe);
    bool const isAxeNearBow = bow && axe->GetExactDist2d(bow) < DEVASTATION_BOW_CLEARANCE;
    if (!isAxeNearBow &&
        !GetNearestNonTankPlayerInRadius(bot, DEVASTATION_TANK_CLEARANCE + leadDistance))
    {
        return false;
    }

    std::optional<Position> const step = FindStep(bow, leadDistance);
    if (!step)
        return false;

    return MoveTo(
        MAP_TEMPEST_KEEP, step->GetPositionX(), step->GetPositionY(), step->GetPositionZ(), false,
        false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}

std::optional<Position> KaelthasSunstriderMoveDevastationAwayAction::FindStep(
    Unit* bow, float leadDistance)
{
    Group* group = bot->GetGroup();
    if (!group)
        return std::nullopt;

    std::vector<Player*> nonTanks;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && bot->IsInMap(member) &&
            !PlayerbotAI::IsTank(member))
        {
            nonTanks.push_back(member);
        }
    }

    auto const getSpareRoom = [&](float x, float y)
    {
        float spareRoom = std::numeric_limits<float>::max();
        if (bow)
        {
            spareRoom =
                bow->GetExactDist2d(x, y) - (DEVASTATION_BOW_CLEARANCE + leadDistance);
        }

        for (Player* nonTank : nonTanks)
        {
            spareRoom = std::min(
                spareRoom,
                nonTank->GetExactDist2d(x, y) - (DEVASTATION_TANK_CLEARANCE + leadDistance));
        }

        return spareRoom;
    };

    constexpr float pi = static_cast<float>(M_PI);
    constexpr uint8 numAngles = 16;
    constexpr float lookaheadDistance = PATH_STEP_DISTANCE * 3.0f;
    constexpr float minGain = 0.5f;

    std::optional<Position> best;
    float bestSpareRoom = getSpareRoom(bot->GetPositionX(), bot->GetPositionY()) + minGain;
    for (uint8 i = 0; i < numAngles; ++i)
    {
        float const angle = i * 2.0f * pi / numAngles;
        float const dx = std::cos(angle);
        float const dy = std::sin(angle);
        float const runDistance = GetClearRunDistance(bot, angle, lookaheadDistance, {});
        float const spareRoom = getSpareRoom(
            bot->GetPositionX() + runDistance * dx, bot->GetPositionY() + runDistance * dy);
        if (spareRoom <= bestSpareRoom)
            continue;

        float stepX;
        float stepY;
        float stepZ;
        if (CanTakeStepTowards(
                bot, bot->GetPositionX() + PATH_STEP_DISTANCE * dx,
                bot->GetPositionY() + PATH_STEP_DISTANCE * dy, PATH_STEP_DISTANCE, stepX, stepY,
                stepZ))
        {
            best = Position(stepX, stepY, stepZ);
            bestSpareRoom = spareRoom;
        }
    }

    return best;
}

bool KaelthasSunstriderLootLegendaryWeaponsAction::Execute(Event /*event*/)
{
    for (LegendaryWeapon const& weapon : LEGENDARY_WEAPONS)
    {
        if (!IsLegendaryWeaponForBot(botAI, weapon.npc) ||
            bot->HasItemCount(Id(weapon.item), 1, false))
        {
            continue;
        }

        // A weapon the bot can't loot yet, such as one still alive, doesn't hold up the next one.
        Creature* deadWeapon = GetDeadLegendaryWeapon(botAI, Id(weapon.npc));
        if (!deadWeapon)
            continue;

        LootObject loot(bot, deadWeapon->GetGUID());
        if (!loot.IsLootPossible(bot))
            continue;

        return LootWeapon(deadWeapon, loot, Id(weapon.item));
    }

    return false;
}

bool KaelthasSunstriderLootLegendaryWeaponsAction::LootWeapon(
    Creature* weapon, LootObject const& loot, uint32 itemId)
{
    ItemPosCountVec dest;
    if (bot->CanStoreNewItem(NULL_BAG, NULL_SLOT, dest, itemId, 1) != EQUIP_ERR_OK)
        return false;

    context->GetValue<LootObject>("loot target")->Set(loot);

    // A dead weapon can be looted within INTERACTION_DISTANCE (5.5 yd edge to edge, in 3D). The
    // bot moves in once it is 1 yd short of that and stops 3.5 yd from the weapon's center, which
    // keeps it within reach.
    constexpr float moveDistance = INTERACTION_DISTANCE - 1.0f;
    constexpr float stopDistance = INTERACTION_DISTANCE - 2.0f;
    if (bot->GetDistance2d(weapon) > moveDistance)
    {
        float const angle = weapon->GetAngle(bot);
        float const targetX = weapon->GetPositionX() + std::cos(angle) * stopDistance;
        float const targetY = weapon->GetPositionY() + std::sin(angle) * stopDistance;

        // MoveTo returns false for a repeat of the same move, even with the bot still on its way.
        // Returning false would let follow or the move to the revival waiting position take over.
        bool const moved = MoveTo(
            MAP_TEMPEST_KEEP, targetX, targetY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_COMBAT, true, false);

        return moved || bot->isMoving();
    }

    // OpenLootAction returns true for a bare stop without opening the loot, so the bot stops here
    // and opens it on the next tick. This returns true so that no other move starts in between.
    if (bot->isMoving())
    {
        bot->StopMoving();
        return true;
    }

    OpenLootAction open(botAI);
    if (!open.Execute(Event()))
        return false;

    // Each weapon also has a 0.2% chance to drop a recipe and the same chance to drop a schematic.
    // Either one can come before the weapon in the loot.
    std::vector<LootItem> const& items = weapon->loot.items;
    auto const lootItem = std::ranges::find(items, itemId, &LootItem::itemid);
    if (lootItem == items.end())
        return false;

    bot->SetLootGUID(weapon->GetGUID());

    uint8 const weaponIndex = static_cast<uint8>(std::distance(items.begin(), lootItem));
    WorldPacket* packet = new WorldPacket(CMSG_AUTOSTORE_LOOT_ITEM, 1);
    *packet << weaponIndex;
    bot->GetSession()->QueuePacket(packet);

    return true;
}

bool KaelthasSunstriderEquipLegendaryWeaponsAction::Execute(Event /*event*/)
{
    // One weapon at a time, because the core refuses a second weapon swap in combat until the
    // global cooldown from the first ends.
    return std::ranges::any_of(LEGENDARY_WEAPONS, [this](LegendaryWeapon const& weapon)
    {
        Item* item = GetLegendaryWeaponToEquip(botAI, weapon);
        return item && EquipWeapon(item, GetLegendaryWeaponSlot(bot, weapon.item));
    });
}

// Equipping a weapon stops channels and Auto Shot. Bots let a channel finish first, but not Auto
// Shot, because it doesn't end by itself.
bool KaelthasSunstriderEquipLegendaryWeaponsAction::isUseful()
{
    return !bot->IsNonMeleeSpellCast(false, false, true);
}

bool KaelthasSunstriderEquipLegendaryWeaponsAction::EquipWeapon(Item* weapon, uint8 slot)
{
    // The core refuses to equip a weapon during a cast, and it counts Auto Shot as one.
    bot->CastStop();

    // Moves an equipped item into the first free backpack slot so the slot it leaves can be
    // filled. False means the item is still equipped, for example, because the backpack is full.
    auto const stowEquippedItem = [&](uint8 equipSlot)
    {
        uint16 const from = (INVENTORY_SLOT_BAG_0 << 8) | equipSlot;
        for (uint8 bpSlot = INVENTORY_SLOT_ITEM_START; bpSlot < INVENTORY_SLOT_ITEM_END; ++bpSlot)
        {
            if (bot->GetItemByPos(INVENTORY_SLOT_BAG_0, bpSlot))
                continue;

            bot->SwapItem(from, (INVENTORY_SLOT_BAG_0 << 8) | bpSlot);
            return !bot->GetItemByPos(INVENTORY_SLOT_BAG_0, equipSlot);
        }

        return false;
    };

    // A two-hander takes up the off hand too, so it has to come off before the legendary weapon
    // can go on.
    if (slot == EQUIPMENT_SLOT_OFFHAND)
    {
        Item* mainHand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_MAINHAND);
        if (mainHand && mainHand->GetTemplate()->InventoryType == INVTYPE_2HWEAPON)
            return stowEquippedItem(EQUIPMENT_SLOT_MAINHAND);
    }

    Item* replacedItem = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
    uint32 const inventoryType = weapon->GetTemplate()->InventoryType;
    bool const wasTwoHanded =
        replacedItem && replacedItem->GetTemplate()->InventoryType == INVTYPE_2HWEAPON;
    bool const isTwoHanded = inventoryType == INVTYPE_2HWEAPON;

    // SwapItem doesn't report a failure, so check that the weapon is in its slot. For example, a
    // bot with full bags can't put on a two-hander if it has an off-hand item to take off.
    uint32 const itemId = weapon->GetEntry();
    bot->SwapItem(weapon->GetPos(), (INVENTORY_SLOT_BAG_0 << 8) | slot);
    if (!GetEquippedItemInSlot(bot, slot, itemId))
        return false;

    if (!replacedItem)
        return true;

    // Changing between a two-hander and a one-hander leaves a stale off-hand item behind.
    if (((wasTwoHanded && !isTwoHanded && inventoryType != INVTYPE_SHIELD) ||
         (!wasTwoHanded && isTwoHanded)) &&
        bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND))
    {
        stowEquippedItem(EQUIPMENT_SLOT_OFFHAND);
    }

    // If the bot changed from a two-hander to a one-hander, it fills its off hand from its bags if
    // it can.
    FillEmptySlotFromBags(bot, EQUIPMENT_SLOT_OFFHAND);
    return true;
}

bool KaelthasSunstriderUseLegendaryWeaponsAction::Execute(Event /*event*/)
{
    switch (bot->getClass())
    {
        case CLASS_HUNTER:
            return UseEquippedItem(EQUIPMENT_SLOT_RANGED, TkItems::ITEM_NETHERSTRAND_LONGBOW);
        case CLASS_PALADIN:
        case CLASS_WARRIOR:
            return UseEquippedItem(EQUIPMENT_SLOT_OFFHAND, TkItems::ITEM_PHASESHIFT_BULWARK);
        case CLASS_DRUID:
        case CLASS_MAGE:
        case CLASS_PRIEST:
        case CLASS_SHAMAN:
        case CLASS_WARLOCK:
            return UseEquippedItem(EQUIPMENT_SLOT_MAINHAND, TkItems::ITEM_STAFF_OF_DISINTEGRATION);
        default:
            return false;
    }
}

bool KaelthasSunstriderUseLegendaryWeaponsAction::UseEquippedItem(uint8 slot, TkItems itemId)
{
    Item* item = GetEquippedItemInSlot(bot, slot, Id(itemId));
    if (!item || bot->CanUseItem(item) != EQUIP_ERR_OK)
        return false;

    // Skip autorepeat spells, or hunters could never make Nether Spikes while Auto Shot is on.
    if (bot->IsNonMeleeSpellCast(true, false, true))
        return false;

    ItemTemplate const* proto = item->GetTemplate();
    uint32 spellId = 0;
    for (uint8 i = 0; i < MAX_ITEM_PROTO_SPELLS; ++i)
    {
        if (proto->Spells[i].SpellId > 0 &&
            proto->Spells[i].SpellTrigger == ITEM_SPELLTRIGGER_ON_USE)
        {
            spellId = proto->Spells[i].SpellId;
            break;
        }
    }

    // HandleUseItemOpcode doesn't report a failure, so check first. For example, the legendary
    // weapons cannot be used while silenced, because silence blocks the spells they cast.
    if (!spellId || !botAI->CanCastSpell(spellId, bot, false, nullptr, item))
        return false;

    uint8 const bagIndex = item->GetBagSlot();
    uint8 const castCount = 1;
    uint32 const glyphIndex = 0;
    uint8 const castFlags = 0;
    uint32 const targetFlag = TARGET_FLAG_UNIT;

    WorldPacket packet(CMSG_USE_ITEM);
    packet << bagIndex << slot << castCount << spellId << item->GetGUID() << glyphIndex;
    packet << castFlags << targetFlag << bot->GetPackGUID();

    bot->GetSession()->HandleUseItemOpcode(packet);
    return true;
}

// This strategy has bots equip legendary weapons, which are then taken away, so it also has to put
// the bots' own weapons back on. It handles only the weapon slots because those are all it changed.
bool KaelthasSunstriderReequipGearAction::Execute(Event /*event*/)
{
    bool filled = false;
    for (uint8 const slot : WEAPON_SLOTS)
    {
        if (FillEmptySlotFromBags(bot, slot))
            filled = true;
    }

    return filled;
}

bool KaelthasSunstriderRecordPullAction::Execute(Event /*event*/)
{
    return EmplaceIfUnset(TkState(bot->GetInstanceId()).kaelthasPullMs, getMSTime());
}

bool KaelthasSunstriderAssistTankSelectBossAction::Execute(Event /*event*/)
{
    return SelectTarget(botAI, GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER));
}

bool KaelthasSunstriderAvoidFlameStrikeAction::Execute(Event /*event*/)
{
    Unit* flameStrike = GetNearestFlameStrikeInRadius(bot, FLAME_STRIKE_CLEARANCE);
    if (!flameStrike)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);

    // FleePosition moves melee only sideways around their target or toward it, unless they are
    // tanking it. Melee close to Kael's center would circle him without ever getting clear and end
    // up back where they started when the blast goes off.
    Unit* target = AI_VALUE(Unit*, "current target");
    if (PlayerbotAI::IsMelee(bot) && (!target || target->GetVictim() != bot))
    {
        std::optional<Position> const exitPosition = FindMeleeExit(flameStrike);
        float stepX;
        float stepY;
        float stepZ;
        if (exitPosition &&
            CanTakeStepTowards(
                bot, exitPosition->GetPositionX(), exitPosition->GetPositionY(),
                PATH_STEP_DISTANCE, stepX, stepY, stepZ))
        {
            // The priority is forced so that no other move replaces this one before the bot is out.
            return MoveTo(
                MAP_TEMPEST_KEEP, stepX, stepY, stepZ, false, false, false, false,
                MovementPriority::MOVEMENT_FORCED, true, false);
        }
    }

    constexpr uint32 minInterval = 0;
    return FleePosition(flameStrike->GetPosition(), FLAME_STRIKE_CLEARANCE, minInterval);
}

// The nearest clear position in melee range of Kael that the bot can get to at least 1s before the
// blast, because the way there can go through the Flame Strike. Otherwise, the nearest clear
// position anywhere.
std::optional<Position> KaelthasSunstriderAvoidFlameStrikeAction::FindMeleeExit(Unit* flameStrike)
{
    Unit* kaelthas = GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER);
    float const maxKaelthasDistance =
        kaelthas ? bot->GetMeleeRange(kaelthas) - KAELTHAS_MELEE_RANGE_INSET : 0.0f;

    Aura const* countdown = flameStrike->GetAura(Id(TkSpells::SPELL_FLAME_STRIKE_COUNTDOWN));
    float const secondsToBlast =
        countdown ? static_cast<float>(countdown->GetDuration()) / IN_MILLISECONDS : 0.0f;
    float const maxRunDistance = bot->GetSpeed(MOVE_RUN) * (secondsToBlast - 1.0f);

    std::optional<Position> nearest;
    std::optional<Position> nearestInMelee;
    float nearestDistance = std::numeric_limits<float>::max();
    float nearestInMeleeDistance = std::numeric_limits<float>::max();
    constexpr uint8 numAngles = 32;
    constexpr float angleStep = 2.0f * static_cast<float>(M_PI) / numAngles;
    for (uint8 i = 0; i < numAngles; ++i)
    {
        float const angle = i * angleStep;
        float const x =
            flameStrike->GetPositionX() + FLAME_STRIKE_MELEE_EXIT_DISTANCE * std::cos(angle);
        float const y =
            flameStrike->GetPositionY() + FLAME_STRIKE_MELEE_EXIT_DISTANCE * std::sin(angle);

        float const distance = bot->GetExactDist2d(x, y);
        bool const isNearest = distance < nearestDistance;
        bool const isNearestInMelee = distance < nearestInMeleeDistance &&
            distance <= maxRunDistance && kaelthas &&
            kaelthas->GetExactDist2d(x, y) <= maxKaelthasDistance;
        if (!isNearest && !isNearestInMelee)
            continue;

        float exitX;
        float exitY;
        float exitZ;
        if (!CanTakeStepTowards(bot, x, y, distance, exitX, exitY, exitZ))
            continue;

        if (isNearest)
        {
            nearest = Position(exitX, exitY, exitZ);
            nearestDistance = distance;
        }

        if (isNearestInMelee)
        {
            nearestInMelee = Position(exitX, exitY, exitZ);
            nearestInMeleeDistance = distance;
        }
    }

    return nearestInMelee ? nearestInMelee : nearest;
}

bool KaelthasSunstriderTanksPositionBossAction::Execute(Event /*event*/)
{
    Unit* kaelthas = GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER);
    if (!kaelthas || kaelthas->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
        return false;

    // Any tank Kael attacks moves him to the Kael tank position, but only the main tank picks him
    // up on its own.
    if (IsKaelthasTank(bot) && AI_VALUE(Unit*, "current target") != kaelthas)
        return Attack(kaelthas);

    if (kaelthas->GetVictim() != bot || !bot->IsWithinMeleeRange(kaelthas))
        return false;

    if (ShouldHoldMeleeForNetherVapor(botAI, kaelthas))
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, KAELTHAS_TANK_POSITION, TK_ARRIVAL_DISTANCE, kaelthas, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_TEMPEST_KEEP, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool KaelthasSunstriderTanksPositionBossAction::isUseful()
{
    return PlayerbotAI::IsTank(bot);
}

bool KaelthasSunstriderAssignFinalPhaseTargetAction::Execute(Event /*event*/)
{
    if (PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) ||
        PlayerbotAI::IsAssistTankOfIndex(bot, 1, true))
    {
        if (Unit* phoenix = GetAssignedPhoenix())
            return AssistTankPicksUpPhoenix(phoenix);

        Unit* kaelthas = GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER);
        if (!kaelthas || kaelthas->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE))
            return false;

        return AI_VALUE(Unit*, "current target") != kaelthas && Attack(kaelthas);
    }

    return NonTanksAssignTargetAndAvoidPhoenixes();
}

bool KaelthasSunstriderAssignFinalPhaseTargetAction::isUseful()
{
    Unit* kaelthas = GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER);
    if (!kaelthas)
        return false;

    if (IsKaelthasTank(bot) || (PlayerbotAI::IsTank(bot) && kaelthas->GetVictim() == bot))
        return false;

    return !IsAnyAdvisorAlive(bot);
}

// If there is more than one Phoenix up, the assist tanks will each pick up one.
Unit* KaelthasSunstriderAssignFinalPhaseTargetAction::GetAssignedPhoenix()
{
    std::vector<Unit*> const phoenixes = GetActivePhoenixes(botAI);
    if (phoenixes.empty())
        return nullptr;

    if (!PlayerbotAI::IsAssistTankOfIndex(bot, 0, true) && phoenixes.size() >= 2)
        return phoenixes[1];

    return phoenixes[0];
}

bool KaelthasSunstriderAssignFinalPhaseTargetAction::AssistTankPicksUpPhoenix(Unit* phoenix)
{
    if (AI_VALUE(Unit*, "current target") != phoenix)
        return Attack(phoenix);

    if (phoenix->GetVictim() != bot)
        return false;

    // The Phoenix doesn't leave the ground during Gravity Lapse.
    if (bot->HasAura(Id(TkSpells::SPELL_GRAVITY_LAPSE_AURA)))
        return false;

    // The Phoenix trails the tank on the raid's side, at the distance it stops chasing, so the tank
    // keeps the raid that much farther away than the Phoenix's clearance.
    float const safeDistance = PHOENIX_CLEARANCE + GetChaseStopDistance(bot, phoenix);
    if (!GetNearestNonTankPlayerInRadius(bot, safeDistance))
        return false;

    // MoveFromGroup measures edge to edge, while safeDistance is center to center.
    return MoveFromGroup(safeDistance - bot->GetCombatReach() - DEFAULT_COMBAT_REACH);
}

// Priority: (1) Kael with Shock Barrier (to interrupt Pyroblast), (2) Phoenix Eggs (ranged only, so
// melee don't waste time or risk getting hit by Flame Strike running to them), (3) Kael without
// Shock Barrier, and (4) Phoenixes (ranged only, during Kael's scene at 50% health).
bool KaelthasSunstriderAssignFinalPhaseTargetAction::NonTanksAssignTargetAndAvoidPhoenixes()
{
    std::vector<Unit*> const phoenixes = GetActivePhoenixes(botAI);
    Unit* nearestPhoenix = nullptr;
    float nearestDistance = PHOENIX_CLEARANCE;
    for (Unit* phoenix : phoenixes)
    {
        float const distance = bot->GetExactDist2d(phoenix);
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearestPhoenix = phoenix;
        }
    }

    // During Gravity Lapse, bots hover too high for Burn to reach them.
    if (nearestPhoenix && !bot->HasAura(Id(TkSpells::SPELL_GRAVITY_LAPSE_AURA)) &&
        !GetNearestFlameStrikeInRadius(bot, FLAME_STRIKE_HOLD_DISTANCE))
    {
        return MoveAway(nearestPhoenix, PHOENIX_CLEARANCE - nearestDistance);
    }

    Unit* kaelthas = GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER);
    bool const isKaelthasAttackable =
        kaelthas && !kaelthas->HasUnitFlag(UNIT_FLAG_NON_ATTACKABLE);

    Unit* target = nullptr;
    if (isKaelthasAttackable && kaelthas->HasAura(Id(TkSpells::SPELL_SHOCK_BARRIER)))
        target = kaelthas;
    else if (Creature* egg = PlayerbotAI::IsRanged(bot) ? GetPhoenixEgg(bot) : nullptr)
        target = egg;
    else if (isKaelthasAttackable)
        target = kaelthas;
    else if (PlayerbotAI::IsRanged(bot) && !phoenixes.empty())
        target = phoenixes.front();

    return target && AI_VALUE(Unit*, "current target") != target && Attack(target);
}

// The Infinity Blade removes Mind Control when an ability hits with the hand that holds it. Each
// class uses an ability that does little or no damage to the mind-controlled player.
bool KaelthasSunstriderBreakMindControlAction::Execute(Event /*event*/)
{
    Player* controlledPlayer = GetNearestMindControlledPlayer(bot);
    if (!controlledPlayer)
        return false;

    if (!bot->IsWithinMeleeRange(controlledPlayer))
    {
        // MoveTo returns false for a repeat of the same move, which happens when the controlled
        // player stands still. Returning false would let reach melee turn the bot back to Kael.
        bool const moved = MoveTo(
            MAP_TEMPEST_KEEP, controlledPlayer->GetPositionX(), controlledPlayer->GetPositionY(),
            controlledPlayer->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_COMBAT, true, false);

        return moved || bot->isMoving();
    }

    uint32 spellId = 0;
    switch (bot->getClass())
    {
        case CLASS_DEATH_KNIGHT:
            // Threat of Thassarian adds a hit with the off hand, which holds the dagger. Rank 1
            // obviously deals the least damage and otherwise has the same effect as higher ranks.
            spellId = Id(TkSpells::SPELL_BLOOD_STRIKE_RANK_1);
            break;
        case CLASS_HUNTER:
            spellId = Id(TkSpells::SPELL_WING_CLIP);
            break;
        case CLASS_ROGUE:
            spellId = Id(TkSpells::SPELL_SHIV);
            break;
        case CLASS_SHAMAN:
        {
            // Stormstrike hits with the off hand too, but it does more damage, so shamans use it
            // only while Lava Lash is on cooldown.
            constexpr uint32 lavaLash = Id(TkSpells::SPELL_LAVA_LASH);
            spellId = botAI->CanCastSpell(lavaLash, controlledPlayer) ?
                lavaLash : Id(TkSpells::SPELL_STORMSTRIKE);
            break;
        }
        case CLASS_WARRIOR:
            spellId = Id(TkSpells::SPELL_SUNDER_ARMOR);
            break;
        default:
            return false;
    }

    return IsInSpellReach(bot, controlledPlayer, spellId) &&
        botAI->CanCastSpell(spellId, controlledPlayer) &&
        botAI->CastSpell(spellId, controlledPlayer);
}

// Gravity Lapse doesn't make bots fly by itself, because they have no handler for flight packets
// and otherwise get their flight flags only when they move. So this action sets the flags, spreads
// bots out in the air, and drops them when Gravity Lapse ends.
bool KaelthasSunstriderSpreadOutInMidairAction::Execute(Event /*event*/)
{
    if (!bot->HasAura(Id(TkSpells::SPELL_GRAVITY_LAPSE_AURA)))
        return DropToGround();

    return HoverAndSpread();
}

// The drop is a jump spline with the timing of a free fall. Clients are told that the bot can't fly
// anymore only once it lands, because telling them in midair may put it straight on the ground.
bool KaelthasSunstriderSpreadOutInMidairAction::DropToGround()
{
    // The falling flag marks a drop in progress. Bots have to clear it themselves when they land,
    // because otherwise only a client does.
    if (bot->HasUnitMovementFlag(MOVEMENTFLAG_FALLING))
    {
        if (!bot->movespline->Finalized())
            return false;

        bot->RemoveUnitMovementFlag(MOVEMENTFLAG_FALLING | MOVEMENTFLAG_FALLING_FAR);

        if (!bot->IsRooted())
            bot->SendMovementFlagUpdate();

        return true;
    }

    if (!bot->IsFlying() && !bot->CanFly())
        return false;

    bot->StopMoving();

    // A spline that goes straight down turns the bot to face north, so land slightly ahead of it.
    constexpr float forwardOffset = 0.2f;
    float const orientation = bot->GetOrientation();
    float const x = bot->GetPositionX() + std::cos(orientation) * forwardOffset;
    float const y = bot->GetPositionY() + std::sin(orientation) * forwardOffset;
    float const floorZ = bot->GetMapHeight(x, y, bot->GetPositionZ(), true, MAX_FALL_DISTANCE);

    bot->RemoveUnitMovementFlag(
        MOVEMENTFLAG_CAN_FLY | MOVEMENTFLAG_DISABLE_GRAVITY | MOVEMENTFLAG_FLYING);

    float const heightAboveFloor = bot->GetPositionZ() - floorZ;
    if (floorZ > INVALID_HEIGHT && heightAboveFloor > 1.0f)
    {
        bot->AddUnitMovementFlag(MOVEMENTFLAG_FALLING);

        // With this value for both the average and the upward speed, the jump is a free fall from
        // rest.
        float const speed = std::sqrt(
            static_cast<float>(Movement::gravity) * heightAboveFloor / 2.0f);
        bot->GetMotionMaster()->Clear();
        bot->GetMotionMaster()->MoveJump(x, y, floorZ, speed, speed);

        return true;
    }

    if (!bot->IsRooted())
        bot->SendMovementFlagUpdate();

    return false;
}

bool KaelthasSunstriderSpreadOutInMidairAction::HoverAndSpread()
{
    // Each bot turns its push up to 11.5° either way, so that bots pushed apart by the same players
    // don't all move along the same line.
    constexpr float maxAimBias = 0.20f;

    // The knockback is a single spline up and back down, so stop the bot at the peak, halfway
    // through, before it spreads out. Until then, leave the knockback's movement generator alone,
    // because Attack can stop a moving bot that doesn't have one.
    if (bot->IsOnParabolicSpline())
    {
        if (bot->movespline->timePassed() < bot->movespline->Duration() / 2)
            return false;

        bot->StopMoving();
        _aimBias = frand(-maxAimBias, maxAimBias);

        // A bot thrown above the hover heights glides down. Others stay at the height they reached.
        // Each glide ends at its own height, or else most of the raid would stop at the max.
        _glideHeading.reset();
        float const peakFloorZ = bot->GetMapHeight(
            bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), true, MAX_FALL_DISTANCE);
        if (bot->GetPositionZ() - peakFloorZ > GRAVITY_LAPSE_MAX_HOVER_HEIGHT)
        {
            _glideHeading = bot->GetOrientation();
            _glideEndHeight =
                frand(GRAVITY_LAPSE_MIN_HOVER_HEIGHT, GRAVITY_LAPSE_MAX_HOVER_HEIGHT);
        }
    }

    if (!bot->IsFlying() || !bot->CanFly())
    {
        bot->AddUnitMovementFlag(
            MOVEMENTFLAG_CAN_FLY | MOVEMENTFLAG_DISABLE_GRAVITY | MOVEMENTFLAG_FLYING);

        if (!bot->IsRooted())
            bot->SendMovementFlagUpdate();
    }

    // MoveTo refuses to move a bot that still has the knockback's movement generator.
    MotionMaster* motionMaster = bot->GetMotionMaster();
    if (motionMaster->GetMotionSlotType(MOTION_SLOT_CONTROLLED) != NULL_MOTION_TYPE)
        motionMaster->MovementExpiredOnSlot(MOTION_SLOT_CONTROLLED);

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    float const botZ = bot->GetPositionZ();

    float pushX = 0.0f;
    float pushY = 0.0f;
    float closestDist = std::numeric_limits<float>::max();
    Player* nearestHealer = nullptr;
    Player* secondHealer = nullptr;

    // The push is flat. If bots pushed each other up and down too, they would pile up at the min
    // and max heights.
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !bot->IsInMap(member))
            continue;

        if (PlayerbotAI::IsHeal(member))
        {
            if (!nearestHealer || bot->GetExactDist(member) < bot->GetExactDist(nearestHealer))
            {
                secondHealer = nearestHealer;
                nearestHealer = member;
            }
            else if (!secondHealer || bot->GetExactDist(member) < bot->GetExactDist(secondHealer))
            {
                secondHealer = member;
            }
        }

        float const distToMember = bot->GetExactDist2d(member);
        closestDist = std::min(closestDist, distToMember);
        if (distToMember >= GRAVITY_LAPSE_SPREAD_DISTANCE)
            continue;

        float const violation = GRAVITY_LAPSE_SPREAD_DISTANCE - distToMember;

        // Bots straight above or below each other each pick their own direction.
        if (distToMember < 0.1f)
        {
            float const bearing = _aimBias / maxAimBias * static_cast<float>(M_PI);
            pushX += std::cos(bearing) * violation;
            pushY += std::sin(bearing) * violation;
            continue;
        }

        pushX += (botX - member->GetPositionX()) / distToMember * violation;
        pushY += (botY - member->GetPositionY()) / distToMember * violation;
    }

    float const floorZ = bot->GetMapHeight(botX, botY, botZ, true, MAX_FALL_DISTANCE);
    if (floorZ <= INVALID_HEIGHT)
        return false;

    float const cosBias = std::cos(_aimBias);
    float const sinBias = std::sin(_aimBias);
    float const biasedPushX = pushX * cosBias - pushY * sinBias;
    pushY = pushX * sinBias + pushY * cosBias;
    pushX = biasedPushX;

    Unit* kaelthas = GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER);
    if (!kaelthas)
        return false;

    // Bots move away from any Nether Vapor within 12 yd. The distance is measured flat, so that no
    // bot is above a vapor when Gravity Lapse ends and falls onto it. A vapor pushes twice as hard
    // as a player, so a bot between the two moves away from the vapor.
    constexpr float vaporPushWeight = 2.0f;
    bool isNearVapor = false;
    for (Unit* vapor : GetTkAdds(botAI, TkNpcs::NPC_NETHER_VAPOR))
    {
        float const distToVapor = bot->GetExactDist2d(vapor);
        if (distToVapor >= NETHER_VAPOR_CLEARANCE)
            continue;

        isNearVapor = true;
        float const push = (NETHER_VAPOR_CLEARANCE - distToVapor) * vaporPushWeight;

        // A bot straight above or below a vapor moves directly away from Kael.
        float const bearing =
            distToVapor < 0.1f ? kaelthas->GetAngle(bot) : vapor->GetAngle(bot);
        pushX += std::cos(bearing) * push;
        pushY += std::sin(bearing) * push;
    }

    Position const anchor = GetNearestAnchor(kaelthas);
    float const anchorDist = bot->GetExactDist2d(anchor);
    if (anchorDist > GRAVITY_LAPSE_MAX_ANCHOR_DISTANCE)
    {
        float const pull = anchorDist - GRAVITY_LAPSE_MAX_ANCHOR_DISTANCE;
        pushX += (anchor.GetPositionX() - botX) / anchorDist * pull;
        pushY += (anchor.GetPositionY() - botY) / anchorDist * pull;
    }

    // Lean toward the second-nearest healer when that healer is too far away, so that each bot
    // stays in range of two. Staying clear of Nether Beam's jumps comes first, or else the raid
    // would bunch up when few healers are alive. The lean starts at minMoveDistance because bots
    // skip smaller pushes.
    constexpr float minMoveDistance = 4.0f;
    Player* healer = secondHealer ? secondHealer : nearestHealer;
    if (healer && closestDist > NETHER_BEAM_HAZARD_RADIUS &&
        bot->GetExactDist(healer) > GRAVITY_LAPSE_HEALER_DISTANCE)
    {
        constexpr float maxLean = 12.0f;
        float const lean = std::min(
            bot->GetExactDist(healer) - GRAVITY_LAPSE_HEALER_DISTANCE + minMoveDistance,
            maxLean);
        float const bearing = bot->GetAngle(healer);
        pushX += std::cos(bearing) * lean;
        pushY += std::sin(bearing) * lean;
    }

    // Crowded bots drift south, where the room is open. South is toward negative X.
    constexpr float southDrift = 4.0f;
    constexpr float crowdedDistance = GRAVITY_LAPSE_SPREAD_DISTANCE - 2.0f;
    if (closestDist < crowdedDistance &&
        botX > kaelthas->GetPositionX() - GRAVITY_LAPSE_ANCHOR_LINE_LENGTH)
    {
        pushX -= southDrift;
    }

    // MoveInMidair ignores moves of 1 yd or less, so the glide is over once the bot is that close
    // to its end height.
    if (_glideHeading)
    {
        if (botZ - floorZ > _glideEndHeight + 1.0f)
            return GlideDown(kaelthas, pushX, pushY, isNearVapor, floorZ + _glideEndHeight);

        _glideHeading.reset();
    }

    // A bot clear of Nether Beam's jumps and of every Nether Vapor skips any push under 4 yd,
    // unless it is too low.
    if (closestDist > NETHER_BEAM_CLEARANCE && !isNearVapor &&
        botZ - floorZ >= GRAVITY_LAPSE_MIN_HOVER_HEIGHT &&
        std::hypot(pushX, pushY) < minMoveDistance)
    {
        return false;
    }

    // A bot covers 40% of its push in each move, so the raid spreads out over several moves.
    constexpr float stepFraction = 0.4f;
    float const targetX = botX + pushX * stepFraction;
    float const targetY = botY + pushY * stepFraction;
    float const targetFloorZ = bot->GetMapHeight(
        targetX, targetY, botZ, true, MAX_FALL_DISTANCE);
    if (targetFloorZ <= INVALID_HEIGHT ||
        !IsOverRoomFloor(targetX, targetY, targetFloorZ, kaelthas->GetPositionZ()))
    {
        return false;
    }

    float const targetZ = std::clamp(
        botZ, targetFloorZ + GRAVITY_LAPSE_MIN_HOVER_HEIGHT,
        targetFloorZ + GRAVITY_LAPSE_MAX_HOVER_HEIGHT);

    return MoveInMidair(targetX, targetY, targetZ);
}

// Return the point nearest the bot on the line running south from Kael. The raid spreads out around
// that line instead of around Kael, because the room is open to the south but not to the north.
Position KaelthasSunstriderSpreadOutInMidairAction::GetNearestAnchor(Unit* kaelthas) const
{
    float const kaelthasX = kaelthas->GetPositionX();
    float const x = std::clamp(
        bot->GetPositionX(), kaelthasX - GRAVITY_LAPSE_ANCHOR_LINE_LENGTH, kaelthasX);
    return Position(x, kaelthas->GetPositionY(), kaelthas->GetPositionZ());
}

// Bring a bot thrown above the hover heights down to its own height at a 50° angle, the way a
// player would fly, instead of nearly straight down.
bool KaelthasSunstriderSpreadOutInMidairAction::GlideDown(
    Unit* kaelthas, float pushX, float pushY, bool isNearVapor, float desiredZ)
{
    constexpr float pi = static_cast<float>(M_PI);

    // Head where the push points, or keep going the same way if there is hardly any push.
    constexpr float minPushDistance = 2.5f;
    float const heading = *_glideHeading;
    float newHeading = heading;
    if (std::hypot(pushX, pushY) >= minPushDistance)
        newHeading = std::atan2(pushY, pushX);

    // Near a Nether Vapor, turn away at once. Otherwise, turn gradually, and curve around before
    // reaching the edge of the raid's area instead of flying farther out.
    if (!isNearVapor)
    {
        constexpr float curveDistance = GRAVITY_LAPSE_MAX_ANCHOR_DISTANCE - 10.0f;
        Position const anchor = GetNearestAnchor(kaelthas);
        if (bot->GetExactDist2d(anchor) > curveDistance)
        {
            float const awayAngle = anchor.GetAngle(bot);
            float const offset = std::remainder(newHeading - awayAngle, 2.0f * pi);
            if (std::fabs(offset) < pi / 2.0f)
                newHeading = awayAngle + std::copysign(pi / 2.0f, offset);
        }

        constexpr float maxTurn = pi / 9.0f; // 20°
        float const turn = std::remainder(newHeading - heading, 2.0f * pi);
        newHeading = heading + std::clamp(turn, -maxTurn, maxTurn);
    }

    _glideHeading = newHeading;

    constexpr float maxDrop = 7.0f;
    constexpr float glideAngle = pi / 3.6f; // 50°
    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    float const botZ = bot->GetPositionZ();
    float const drop = std::min(maxDrop, botZ - desiredZ);
    float const forward = drop / std::tan(glideAngle);
    float targetX = botX + std::cos(newHeading) * forward;
    float targetY = botY + std::sin(newHeading) * forward;
    float const targetZ = botZ - drop;

    // Drop straight down where the glide would leave the room.
    float const targetFloorZ = bot->GetMapHeight(
        targetX, targetY, targetZ, true, MAX_FALL_DISTANCE);
    if (targetFloorZ <= INVALID_HEIGHT ||
        !IsOverRoomFloor(targetX, targetY, targetFloorZ, kaelthas->GetPositionZ()))
    {
        targetX = botX;
        targetY = botY;
    }

    return MoveInMidair(targetX, targetY, targetZ);
}

bool KaelthasSunstriderSpreadOutInMidairAction::MoveInMidair(float x, float y, float z)
{
    if (!bot->GetMap()->CheckCollisionAndGetValidCoords(
            bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), x, y, z, false))
    {
        return false;
    }

    if (bot->GetExactDist(x, y, z) <= 1.0f)
        return false;

    return MoveTo(
        MAP_TEMPEST_KEEP, x, y, z, false, false, false, true,
        MovementPriority::MOVEMENT_FORCED, false, false);
}

// Kael's room has walkable ledges along its walls and outside its windows that players can't reach,
// and the windows slope up from the north edge of the floor. A bot over them lands on them when
// Gravity Lapse ends. So bots hover only over the navmesh at about Kael's height.
bool KaelthasSunstriderSpreadOutInMidairAction::IsOverRoomFloor(
    float x, float y, float floorZ, float kaelthasZ) const
{
    // The floor is 1.9 yd below Kael's dais to 2.3 yd above it, and the ledges are at least 10 yd
    // above the dais.
    constexpr float maxFloorHeightFromKaelthas = 3.0f;
    if (std::fabs(floorZ - kaelthasZ) > maxFloorHeightFromKaelthas)
        return false;

    dtNavMeshQuery const* query =
        bot->GetMap()->GetMapCollisionData().GetMMapData().GetNavMeshQuery();
    if (!query)
        return true;  // Without mmaps, only the height check applies.

    dtQueryFilter filter;
    filter.setIncludeFlags(NAV_GROUND);

    // The navmesh takes points as (y, z, x), because its up axis is y.
    float const point[3] = {y, floorZ, x};
    float const extents[3] = {1.0f, 1.0f, 1.0f};
    float nearest[3];
    dtPolyRef polyRef = 0;
    return dtStatusSucceed(query->findNearestPoly(point, extents, &filter, &polyRef, nearest)) &&
        polyRef;
}

bool KaelthasSunstriderSetPetStanceAction::Execute(Event /*event*/)
{
    Unit* kaelthas = GetTkBoss(bot, TkBosses::DATA_KAELTHAS_SUNSTRIDER);
    return kaelthas && SetMinionStancesForHold(
        bot, IsKaelthasAdvisorPetHoldActive(botAI, kaelthas), _previousReactStates);
}

bool KaelthasSunstriderSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}

bool KaelthasSunstriderAnnounceClassRolesAction::Execute(Event /*event*/)
{
    return UpdateKaelthasClassRoleAnnouncement(botAI);
}

bool KaelthasSunstriderAnnounceClassRolesAction::isUseful()
{
    return IsMechanicTrackerBot(bot, MAP_TEMPEST_KEEP);
}
