/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BTActions.h"
#include "BTHelpers.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <list>
#include <optional>
#include <utility>

using namespace BtHelpers;
using namespace EncounterHelpers;

// Shared

bool BlackTempleResetEncounterStatesAction::Execute(Event /*event*/)
{
    bool reset = false;

    Action* petAction = context->GetAction("black temple set pet stance");
    if (petAction && static_cast<BlackTempleSetPetStanceAction*>(petAction)->ResetPetStance())
        reset = true;

    Action* spineRemoverAction =
        context->GetAction("high warlord naj'entus remove impaling spine");
    if (spineRemoverAction &&
        static_cast<HighWarlordNajentusRemoveImpalingSpineAction*>(
            spineRemoverAction)->ResetEncounterState())
    {
        reset = true;
    }

    Action* spineThrowerAction = context->GetAction("high warlord naj'entus throw impaling spine");
    if (spineThrowerAction &&
        static_cast<HighWarlordNajentusThrowImpalingSpineAction*>(
            spineThrowerAction)->ResetEncounterState())
    {
        reset = true;
    }

    Action* kiteAction = context->GetAction("supremus kite boss");
    if (kiteAction && static_cast<SupremusKiteBossAction*>(kiteAction)->ResetEncounterState())
        reset = true;

    Action* fireAvoidAction = context->GetAction("supremus move away from fire");
    if (fireAvoidAction &&
        static_cast<SupremusMoveAwayFromFireAction*>(fireAvoidAction)->ResetEncounterState())
    {
        reset = true;
    }

    Action* fireReachAction = context->GetAction("supremus reach around fire");
    if (fireReachAction &&
        static_cast<SupremusReachAroundFireAction*>(fireReachAction)->ResetEncounterState())
    {
        reset = true;
    }

    Action* fatalAttractionAction = context->GetAction("mother shahraz break fatal attraction");
    if (fatalAttractionAction &&
        static_cast<MotherShahrazBreakFatalAttractionAction*>(
            fatalAttractionAction)->ResetEncounterState())
    {
        reset = true;
    }

    Action* gathiosTankAction = context->GetAction("illidari council main tank position gathios");
    if (gathiosTankAction &&
        static_cast<IllidariCouncilMainTankPositionGathiosAction*>(
            gathiosTankAction)->ResetTankStep())
    {
        reset = true;
    }

    Action* zerevorTankAction = context->GetAction("illidari council mage tank position zerevor");
    if (zerevorTankAction &&
        static_cast<IllidariCouncilMageTankPositionZerevorAction*>(
            zerevorTankAction)->ResetTankStep())
    {
        reset = true;
    }

    Action* councilPetAction = context->GetAction("illidari council set pet stance");
    if (councilPetAction &&
        static_cast<IllidariCouncilSetPetStanceAction*>(councilPetAction)->ResetPetStance())
    {
        reset = true;
    }

    Action* illidanTankAction = context->GetAction("illidan stormrage main tank reposition boss");
    if (illidanTankAction &&
        static_cast<IllidanStormrageMainTankRepositionBossAction*>(
            illidanTankAction)->ResetEncounterState())
    {
        reset = true;
    }

    Action* flameTankAction = context->GetAction("illidan stormrage assist tanks handle flames");
    if (flameTankAction &&
        static_cast<IllidanStormrageAssistTanksHandleFlamesAction*>(
            flameTankAction)->ResetEncounterState())
    {
        reset = true;
    }

    Action* illidanPetAction = context->GetAction("illidan stormrage set pet stance");
    if (illidanPetAction &&
        static_cast<IllidanStormrageSetPetStanceAction*>(illidanPetAction)->ResetPetStance())
    {
        reset = true;
    }

    if (!IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE))
        return reset;

    reset |= BtResetInstance(bot->GetInstanceId());
    reset |= PruneShadowmoonReaverAbsorptionStarts(bot);

    reset |= ClearStrategyTargetIcon(bot, RtiTargetValue::skullIndex, {
        Id(BtNpcs::NPC_ASHTONGUE_CHANNELER),
        Id(BtNpcs::NPC_ASHTONGUE_SORCERER),
    });

    return reset;
}

bool BlackTempleAssignClassRolesAction::Execute(Event /*event*/)
{
    return UpdateBtClassRoles(botAI);
}

bool BlackTempleRecordBossPullAction::Execute(Event /*event*/)
{
    return EmplaceIfUnset(BtState(bot->GetInstanceId()).bossPullMs, getMSTime());
}

bool BlackTempleSelectTargetForHoldAction::Execute(Event /*event*/)
{
    std::optional<BtPullHold> const hold = GetBtPullHold(bot);
    return hold && SelectTarget(botAI, GetBtBoss(bot, hold->boss));
}

bool BlackTempleSelectTargetForHoldAction::isUseful()
{
    return botAI->GetState() == BOT_STATE_NON_COMBAT;
}

bool BlackTempleSetPetStanceAction::Execute(Event /*event*/)
{
    return SetMinionStancesForHold(bot, IsPetPullHoldActive(bot), _previousReactStates);
}

bool BlackTempleSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}

bool BlackTempleMisdirectToMainTankAction::Execute(Event /*event*/)
{
    Unit* boss = GetBtBoss(bot, _boss);
    if (!boss)
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank || !mainTank->IsAlive())
        return false;

    return MisdirectToTank(botAI, boss, mainTank);
}

// The boss's victim moves to the position so the boss follows. With _allTanks, every tank moves
// there while the boss is on any tank. A tank moves only while it is in melee range of the boss.
// Gurtogg's Fel Rage target can be a healer or DPS, who moves there at any distance from him.
bool BlackTemplePositionBossAction::Execute(Event /*event*/)
{
    Unit* boss = GetBtBoss(bot, _boss);
    if (!boss)
        return false;

    if (AI_VALUE(Unit*, "current target") != boss)
        return Attack(boss);

    Unit* victim = boss->GetVictim();
    if (!victim)
        return false;

    if (victim != bot)
    {
        Player* playerVictim = victim->ToPlayer();
        if (!_allTanks || !playerVictim || !PlayerbotAI::IsTank(playerVictim))
            return false;
    }

    if (PlayerbotAI::IsTank(bot) && !bot->IsWithinMeleeRange(boss))
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(bot, _position, BT_ARRIVAL_DISTANCE, boss, moveX, moveY, backwards))
        return false;

    // For Gurtogg's Fel Rage target, who can be a caster.
    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool BlackTempleSpreadRangedAction::Execute(Event /*event*/)
{
    if (IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT)) // FleePosition()'s priority
        return false;

    Player* nearestPlayer = GetNearestPlayerInRadius(bot, _distance);
    return nearestPlayer && FleePosition(nearestPlayer->GetPosition(), _distance);
}

bool BlackTempleCastSpellReflectionAction::Execute(Event /*event*/)
{
    uint32 const spellId = Id(BtSpells::SPELL_SPELL_REFLECTION);
    return botAI->CanCastSpell(spellId, bot) && botAI->CastSpell(spellId, bot);
}

// Trash

// Damage on the Sister of Pleasure is split evenly with her Sister of Pain, and they have equal
// health, so killing Pleasure kills both without anyone hitting Pain through Shell of Pain.
bool SisterOfPleasureMarkWithSkullAction::Execute(Event /*event*/)
{
    return MarkTargetWithSkull(bot, FindLinkedSisterOfPleasure(botAI));
}

bool SisterOfPleasureFocusDpsAction::Execute(Event /*event*/)
{
    Unit* pain = FindEngagedSisterOfPain(botAI);
    if (!pain)
        return false;

    if (StopAttackingTarget(bot, pain))
        return true;

    // With no other add to attack, the bot keeps Pain selected to stay in its combat engine but
    // does not attack (due to the hold multiplier).
    Unit* next = FindLinkedSisterOfPleasure(botAI, pain);
    if (!next)
        next = AI_VALUE(Unit*, "dps target");

    return next && next != pain && Attack(next);
}

// Shell of Pain returns 2,500 shadow damage for every melee hit and reflects single-target spells,
// so a pet on a held Pain is sent to another target, or waits passive by its owner if there is
// none. The stance is restored here rather than by the Black Temple reset, which runs every second
// outside encounters and would undo the hold. It comes back once the Pain dies or is not held.
bool SisterOfPainControlPetAction::Execute(Event /*event*/)
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet || !pet->IsAlive())
        return false;

    Unit* pain = pet->GetVictim();
    if (!IsSisterOfPainHeld(botAI, pain))
        pain = _heldPain.IsEmpty() ? nullptr : botAI->GetUnit(_heldPain);

    if (!IsSisterOfPainHeld(botAI, pain))
    {
        _heldPain.Clear();
        return SetMinionStancesForHold(bot, false, _previousReactStates);
    }

    if (Unit* target = GetSisterOfPainPetTarget(botAI, pain, pet))
    {
        _heldPain.Clear();
        bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
        pet->CastStop();
        return CommandPetAttack(pet, target) || restored;
    }

    _heldPain = pain->GetGUID();
    return SetMinionStancesForHold(bot, true, _previousReactStates);
}

bool ShadowmoonReaverStopWandAction::Execute(Event /*event*/)
{
    bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
    return true;
}

// Imps, water elementals, succubi, and felhunters are kept off Reavers while anything else can be
// attacked. With only Reavers left, the pet waits passive by its owner while one is unsafe, and is
// sent onto them otherwise. The stance is restored here for the same reason as in
// SisterOfPainControlPetAction, once the pet can attack something again or no Reaver is left.
bool ShadowmoonReaverControlCasterPetAction::Execute(Event /*event*/)
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet)
        return false;

    auto const& reaverGuids = context->GetValue<GuidVector>("shadowmoon reavers")->RefGet();
    if (reaverGuids.empty())
        return SetMinionStancesForHold(bot, false, _previousReactStates);

    Unit* target = FindPetTargetOtherThanReaver(botAI);
    if (!target && IsAnyShadowmoonReaverUnsafeForMagic(botAI))
        return SetMinionStancesForHold(bot, true, _previousReactStates);

    auto const sendPet = [pet](Unit* unit)
    {
        pet->CastStop();
        return CommandPetAttack(pet, unit);
    };

    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    Unit* victim = pet->GetVictim();
    if ((!victim || !victim->IsAlive()) && !pet->HasReactState(REACT_PASSIVE))
    {
        if (target)
            return sendPet(target);

        auto const canAttackReaver = [pet](Unit* unit)
        {
            return unit && unit->IsAlive() &&
                unit->GetEntry() == Id(BtNpcs::NPC_SHADOWMOON_REAVER) &&
                pet->IsValidAttackTarget(unit);
        };

        Unit* ownerTarget = AI_VALUE(Unit*, "current target");
        if (canAttackReaver(ownerTarget))
            return sendPet(ownerTarget);

        for (ObjectGuid const& reaverGuid : reaverGuids)
        {
            Unit* reaver = botAI->GetUnit(reaverGuid);
            if (canAttackReaver(reaver))
                return sendPet(reaver);
        }

        return restored;
    }

    if (!target || !victim || victim->GetEntry() != Id(BtNpcs::NPC_SHADOWMOON_REAVER))
        return restored;

    return sendPet(target);
}

// High Warlord Naj'entus

bool HighWarlordNajentusAssignSpineRemoverAction::Execute(Event /*event*/)
{
    Player* impaled = FindNajentusUnassignedImpaledPlayer(bot);
    if (!impaled)
        return false;

    std::optional<std::vector<NajentusSpineAssignment>>& assignmentsField =
        BtState(bot->GetInstanceId()).najentusSpineAssignments;
    std::vector<NajentusSpineAssignment>& assignments =
        assignmentsField ? *assignmentsField : assignmentsField.emplace();
    std::erase_if(assignments,
        [this, impaled](NajentusSpineAssignment const& assignment)
        {
            return assignment.impaled == impaled->GetGUID() ||
                !IsNajentusImpaled(ObjectAccessor::GetPlayer(*bot, assignment.impaled));
        });

    Player* remover = FindNajentusSpineRemover(bot, impaled);
    if (!remover)
        return false;

    assignments.push_back({ impaled->GetGUID(), remover->GetGUID() });
    return true;
}

bool HighWarlordNajentusRemoveImpalingSpineAction::Execute(Event /*event*/)
{
    Player* impaled = GetNajentusImpaledPlayerToFree(bot);
    if (!impaled)
        return false;

    // The spine is summoned where the impaled player stands so this distance can be minimal.
    constexpr float searchRadius = 5.0f;
    GameObject* spineGo = impaled->FindNearestGameObject(
        Id(BtObjects::GO_NAJENTUS_SPINE), searchRadius, true);
    if (!spineGo)
        return false;

    // For realism, a reaction delay of 1 to 2s per spine before clicking or moving to it.
    constexpr uint32 minReactionMs = 1000;
    constexpr uint32 maxReactionMs = 2000;
    if (spineGo->GetGUID() != _spineGuid)
    {
        _spineGuid = spineGo->GetGUID();
        _reactionStartMs = getMSTime();
        _reactionDelayMs = urand(minReactionMs, maxReactionMs);
    }

    if (!_reactionStartMs || GetMSTimeDiffToNow(*_reactionStartMs) < _reactionDelayMs)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);

    // Players open the spine with a spell that has a 5 yd range, which is 0.5 yd less than its
    // interaction distance. The bot stops short of the spine instead of running all the way to the
    // impaled player.
    float const useDistance = spineGo->GetInteractionDistance() - 0.5f;
    if (!spineGo->IsAtInteractDistance(*bot, useDistance))
    {
        float const stopDistance = useDistance - 0.5f;
        float const angle = spineGo->GetAngle(bot);
        float const targetX = spineGo->GetPositionX() + stopDistance * std::cos(angle);
        float const targetY = spineGo->GetPositionY() + stopDistance * std::sin(angle);

        return MoveTo(
            MAP_BLACK_TEMPLE, targetX, targetY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false);
    }

    spineGo->Use(bot);
    return true;
}

bool HighWarlordNajentusAssignSpineThrowerAction::Execute(Event /*event*/)
{
    Unit* najentus = GetBtBoss(bot, BtBosses::DATA_HIGH_WARLORD_NAJENTUS);
    if (!najentus)
        return false;

    Player* thrower = FindNajentusSpineThrower(bot, najentus);
    if (!thrower)
        return false;

    BtState(bot->GetInstanceId()).najentusSpineThrower = thrower->GetGUID();
    return true;
}

bool HighWarlordNajentusThrowImpalingSpineAction::Execute(Event /*event*/)
{
    Unit* najentus = GetBtBoss(bot, BtBosses::DATA_HIGH_WARLORD_NAJENTUS);
    if (!najentus)
        return false;

    if (!IsInSpellReach(bot, najentus, Id(BtSpells::SPELL_HURL_SPINE)))
    {
        float const approachDist = NAJENTUS_HURL_SPINE_RANGE - NAJENTUS_HURL_SPINE_APPROACH_MARGIN +
            bot->GetCombatReach() + najentus->GetCombatReach();
        float const angle = najentus->GetAngle(bot);
        float const targetX = najentus->GetPositionX() + approachDist * std::cos(angle);
        float const targetY = najentus->GetPositionY() + approachDist * std::sin(angle);

        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        return MoveTo(
            MAP_BLACK_TEMPLE, targetX, targetY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false);
    }

    Aura const* shield = najentus->GetAura(Id(BtSpells::SPELL_TIDAL_SHIELD));
    Item* spine = bot->GetItemByEntry(Id(BtItems::ITEM_NAJENTUS_SPINE));
    if (!shield || !spine)
        return false;

    // For realism, a reaction delay of 0.5 to 1.5s, counted from the shield going up.
    constexpr uint32 minReactionMs = 500;
    constexpr uint32 maxReactionMs = 1500;
    if (!_throwDelayMs)
        _throwDelayMs = urand(minReactionMs, maxReactionMs);

    if (GetAuraElapsedMs(shield) < *_throwDelayMs)
        return false;

    botAI->ImbueItem(spine, najentus);
    BtState(bot->GetInstanceId()).najentusSpineThrowMs = getMSTime();
    _throwDelayMs.reset();
    return true;
}

// Supremus

// Run from Supremus one step at a time, in the direction in which he would take longest to catch
// the bot. Walls, fire, and the edge of the kite area limit how far the bot can run in a direction.
// The bot runs into fire only if that is the one way to stay out of his reach or if it is already
// standing in fire and every way out leads into more.
bool SupremusKiteBossAction::Execute(Event /*event*/)
{
    Unit* supremus = GetBtBoss(bot, BtBosses::DATA_SUPREMUS);
    if (!supremus)
        return false;

    // The kite plans a new heading only once its last step is done.
    if (_lastStepMs && bot->isMoving())
    {
        float const stepMs = PATH_STEP_DISTANCE / bot->GetSpeed(MOVE_RUN) * IN_MILLISECONDS;
        if (GetMSTimeDiffToNow(*_lastStepMs) < stepMs)
            return false;
    }

    float const timeRemaining = GetSupremusFixateTimeRemaining(supremus);
    float const catchDistance = GetSupremusCatchDistance(bot, *supremus);
    // At least the full width of a volcano's clearance, so a bot standing in one can find a way out
    // even with little time left.
    float const probeDistance = std::max(
        bot->GetSpeed(MOVE_RUN) * timeRemaining, 2.0f * SUPREMUS_VOLCANO_CLEARANCE);
    std::vector<SupremusHazard> const& hazards = GetSupremusHazards(botAI);

    constexpr uint32 headingMemoryMs = 2 * IN_MILLISECONDS;
    float const preferredAngle =
        _lastStepMs && GetMSTimeDiffToNow(*_lastStepMs) < headingMemoryMs ?
        _lastAngle : supremus->GetAngle(bot);

    constexpr uint8 numHeadings = 16;
    constexpr float angleStep = 2.0f * static_cast<float>(M_PI) / numHeadings;
    std::array<float, numHeadings> openDistances;
    for (uint8 i = 0; i < numHeadings; ++i)
    {
        float const angle = i * angleStep;
        openDistances[i] = std::min(
            GetCollisionFreeDistance(angle, probeDistance), GetBoundaryDistance(angle));
    }

    auto const isBetter = [](KiteHeading const& a, KiteHeading const& b)
    {
        if (a.timeUntilCaught != b.timeUntilCaught)
            return a.timeUntilCaught > b.timeUntilCaught;

        if (a.fireExitDistance != b.fireExitDistance)
            return a.fireExitDistance < b.fireExitDistance;

        return a.turn < b.turn;
    };

    auto const rankHeadings = [&](std::vector<SupremusHazard> const& fire)
    {
        std::vector<KiteHeading> headings;
        for (uint8 i = 0; i < numHeadings; ++i)
        {
            float const angle = i * angleStep;
            float entryDistance;
            float exitDistance;
            GetFireDistances(fire, angle, entryDistance, exitDistance);
            float const runDistance = std::min(openDistances[i], entryDistance);
            if (runDistance < exitDistance)
                continue;

            float const turn =
                std::abs(std::remainder(angle - preferredAngle, 2.0f * static_cast<float>(M_PI)));
            float const timeUntilCaught =
                SimulateChase(*supremus, timeRemaining, catchDistance, angle, runDistance);
            headings.push_back({ angle, runDistance, exitDistance, turn, timeUntilCaught });
        }

        std::ranges::sort(headings, isBetter);
        return headings;
    };

    std::vector<KiteHeading> headings = rankHeadings(hazards);
    if (!hazards.empty() && (headings.empty() || headings.front().timeUntilCaught != NEVER_CAUGHT))
    {
        std::vector<KiteHeading> ignoringFire = rankHeadings({});
        if (headings.empty() || ignoringFire.front().timeUntilCaught == NEVER_CAUGHT)
            headings = std::move(ignoringFire);
    }

    for (KiteHeading const& heading : headings)
    {
        float const targetX = bot->GetPositionX() + heading.runDistance * std::cos(heading.angle);
        float const targetY = bot->GetPositionY() + heading.runDistance * std::sin(heading.angle);
        float stepX;
        float stepY;
        float stepZ;
        if (!CanTakeStepTowards(
                bot, targetX, targetY, PATH_STEP_DISTANCE, stepX, stepY, stepZ))
        {
            continue;
        }

        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        if (!MoveTo(
                MAP_BLACK_TEMPLE, stepX, stepY, stepZ, false, false, false, false,
                MovementPriority::MOVEMENT_FORCED, true, false))
        {
            return false;
        }

        _lastAngle = heading.angle;
        _lastStepMs = getMSTime();
        return true;
    }

    return false;
}

float SupremusKiteBossAction::GetBoundaryDistance(float angle)
{
    float const x = bot->GetPositionX();
    float const y = bot->GetPositionY();
    float const dx = std::cos(angle);
    float const dy = std::sin(angle);
    float distance = std::numeric_limits<float>::max();
    if (dx > 0.0f)
        distance = std::min(distance, (SUPREMUS_KITE_BOUNDARY_MAX_X - x) / dx);
    else if (dx < 0.0f)
        distance = std::min(distance, (SUPREMUS_KITE_BOUNDARY_MIN_X - x) / dx);

    if (dy > 0.0f)
        distance = std::min(distance, (SUPREMUS_KITE_BOUNDARY_MAX_Y - y) / dy);
    else if (dy < 0.0f)
        distance = std::min(distance, (SUPREMUS_KITE_BOUNDARY_MIN_Y - y) / dy);

    return std::max(0.0f, distance);
}

float SupremusKiteBossAction::GetCollisionFreeDistance(float angle, float maxDistance)
{
    float x = bot->GetPositionX() + maxDistance * std::cos(angle);
    float y = bot->GetPositionY() + maxDistance * std::sin(angle);
    float z = bot->GetMapWaterOrGroundLevel(x, y, bot->GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = bot->GetPositionZ();

    // With failOnCollision off, a run that hits something is cut short there and still returns
    // true. False means a bad point (no navmesh path or no ground), so the heading gets 0 yd.
    if (!bot->GetMap()->CanReachPositionAndGetValidCoords(bot, x, y, z, false, false))
        return 0.0f;

    return bot->GetExactDist2d(x, y);
}

// How far the bot can run before it enters fire, and how far it has to run to get out of any fire
// it is already standing in (0 if it isn't in any).
void SupremusKiteBossAction::GetFireDistances(
    std::vector<SupremusHazard> const& hazards, float angle, float& entryDistance,
    float& exitDistance)
{
    float const dx = std::cos(angle);
    float const dy = std::sin(angle);

    entryDistance = std::numeric_limits<float>::max();
    exitDistance = 0.0f;
    for (SupremusHazard const& hazard : hazards)
    {
        float hazardEntry;
        float hazardExit;
        if (!GetSupremusHazardCrossing(
                hazard, SupremusHazardZone::Safe, bot->GetPosition(), dx, dy, hazardEntry,
                hazardExit))
        {
            continue;
        }

        if (hazardEntry >= 0.0f)
            entryDistance = std::min(entryDistance, hazardEntry);
        else if (hazardExit > 0.0f)
            exitDistance = std::max(exitDistance, hazardExit);
    }
}

float SupremusKiteBossAction::SimulateChase(
    Unit& supremus, float timeRemaining, float catchDistance, float angle, float runDistance)
{
    constexpr float timeStep = 0.25f;
    float const botStep = bot->GetSpeed(MOVE_RUN) * timeStep;
    float const supremusStep = supremus.GetSpeed(MOVE_RUN) * timeStep;
    float const dx = std::cos(angle);
    float const dy = std::sin(angle);
    uint32 const numSteps = static_cast<uint32>(std::ceil(timeRemaining / timeStep));

    float botX = bot->GetPositionX();
    float botY = bot->GetPositionY();
    float supremusX = supremus.GetPositionX();
    float supremusY = supremus.GetPositionY();
    float runLeft = runDistance;
    for (uint32 i = 1; i <= numSteps; ++i)
    {
        float const botMove = std::min(botStep, runLeft);
        runLeft -= botMove;
        botX += botMove * dx;
        botY += botMove * dy;

        float const gap = std::hypot(botX - supremusX, botY - supremusY);
        float const supremusMove = std::min(supremusStep, gap);
        if (gap - supremusMove < catchDistance)
            return i * timeStep;

        supremusX += (botX - supremusX) / gap * supremusMove;
        supremusY += (botY - supremusY) / gap * supremusMove;
    }

    return NEVER_CAUGHT;
}

// Move straight to the nearest point at least 1 yd outside the clearance around Supremus's fire. A
// bot that isn't burning yet takes a route only if it stays out of fire. A burning bot takes the
// route with the least fire on it. In the tank phase, the bot also stays near a healer (see
// SUPREMUS_MAX_HEALER_DISTANCE), and Supremus's tank steps out of Molten Flame only as far as it
// can without moving him (see SUPREMUS_TANK_MAX_DISTANCE).
bool SupremusMoveAwayFromFireAction::Execute(Event /*event*/)
{
    std::vector<SupremusHazard> const& hazards = GetSupremusHazards(botAI);
    bool const isBurning = IsInSupremusHazard(
        hazards, bot->GetPositionX(), bot->GetPositionY(), SupremusHazardZone::Damage);

    constexpr uint32 retryDelayMs = 500;
    if (!isBurning && _lastFailedSearchMs &&
        GetMSTimeDiffToNow(*_lastFailedSearchMs) < retryDelayMs)
    {
        return false;
    }

    Position destination;
    if (!FindSafestNearbyPosition(hazards, isBurning, destination))
    {
        _lastFailedSearchMs = getMSTime();
        return false;
    }

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_BLACK_TEMPLE, destination.GetPositionX(), destination.GetPositionY(),
        bot->GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_FORCED, true,
        false);
}

bool SupremusMoveAwayFromFireAction::isUseful()
{
    return IsInSupremusHazard(
        GetSupremusHazards(botAI), bot->GetPositionX(), bot->GetPositionY(),
        SupremusHazardZone::Safe);
}

bool SupremusMoveAwayFromFireAction::FindSafestNearbyPosition(
    std::vector<SupremusHazard> const& hazards, bool isBurning, Position& destination)
{
    constexpr float maxRadius = 40.0f;
    constexpr float distanceStep = 2.0f;
    constexpr uint8 numAngles = 16;
    constexpr float angleStep = 2.0f * static_cast<float>(M_PI) / numAngles;
    constexpr float clearance = 1.0f;
    constexpr uint32 numDistances = static_cast<uint32>(maxRadius / distanceStep);
    // Points in the same direction cross the same fire, but their lengths under fire can differ by
    // rounding. Comparing lengths in 0.5 yd steps treats them as equal, so the nearest one wins.
    constexpr float underFireBucket = 0.5f;
    constexpr uint8 maxStraightChecks = 16;

    Position const start = bot->GetPosition();
    Unit* supremus = GetBtBoss(bot, BtBosses::DATA_SUPREMUS);
    // Volcanoes are near-lethal, so the tank leaves one even if Supremus follows.
    bool const isInVolcano = std::ranges::any_of(hazards, [&](SupremusHazard const& hazard)
    {
        return hazard.isVolcano && hazard.position.GetExactDist2d(start) < hazard.safeRadius;
    });
    bool const mustHoldSupremus = supremus && !isInVolcano && !IsSupremusKitePhase(supremus) &&
        supremus->GetVictim() == bot && PlayerbotAI::IsTank(bot);
    if (mustHoldSupremus)
    {
        // Any move from farther away than this would bring Supremus after the bot.
        constexpr float tolerance = 0.1f;
        float const followDistance =
            supremus->GetCombatReach() + bot->GetCombatReach() + CONTACT_DISTANCE;
        if (bot->GetExactDist(supremus) > followDistance + tolerance)
            return false;
    }

    auto const holdsSupremus = [&](float x, float y)
    {
        if (!mustHoldSupremus)
            return true;

        float const distance = supremus->GetExactDist2d(x, y);
        return distance >= SUPREMUS_TANK_MIN_DISTANCE && distance <= SUPREMUS_TANK_MAX_DISTANCE;
    };

    std::vector<Position> const healers = GetHealersToStayNear(supremus);
    // A bot already too far from every healer may not move any farther from the nearest one.
    float nearestHealerDistance = std::numeric_limits<float>::max();
    for (Position const& healer : healers)
        nearestHealerDistance = std::min(nearestHealerDistance, healer.GetExactDist2d(start));

    float const maxHealerDistance = std::max(SUPREMUS_MAX_HEALER_DISTANCE, nearestHealerDistance);
    auto const isNearHealer = [&](float x, float y)
    {
        return healers.empty() || std::ranges::any_of(healers, [&](Position const& healer)
        {
            return healer.GetExactDist2d(x, y) <= maxHealerDistance;
        });
    };

    std::vector<std::pair<uint32, Position>> burningRoutes;
    uint8 straightChecks = 0;
    for (uint32 i = 1; i <= numDistances; ++i)
    {
        float const distance = i * distanceStep;
        for (uint8 j = 0; j < numAngles; ++j)
        {
            float const angle = j * angleStep;
            float const x = start.GetPositionX() + distance * std::cos(angle);
            float const y = start.GetPositionY() + distance * std::sin(angle);
            if (!holdsSupremus(x, y) || !isNearHealer(x, y) ||
                IsInSupremusHazard(hazards, x, y, SupremusHazardZone::Safe, clearance))
            {
                continue;
            }

            Position const candidate(x, y, start.GetPositionZ());
            float const underFire = GetLineLengthInSupremusHazards(
                hazards, start, candidate, SupremusHazardZone::Damage);
            if (underFire <= 0.0f)
            {
                if (straightChecks++ >= maxStraightChecks)
                    return false;

                if (CanRunStraightTo(candidate))
                {
                    destination = candidate;
                    return true;
                }

                continue;
            }

            if (isBurning)
            {
                burningRoutes.emplace_back(
                    static_cast<uint32>(underFire / underFireBucket), candidate);
            }
        }
    }

    if (burningRoutes.empty())
        return false;

    std::ranges::stable_sort(
        burningRoutes, [](auto const& a, auto const& b) { return a.first < b.first; });

    for (auto const& route : burningRoutes)
    {
        if (straightChecks++ >= maxStraightChecks)
            break;

        if (CanRunStraightTo(route.second))
        {
            destination = route.second;
            return true;
        }
    }

    destination = burningRoutes.front().second;
    return true;
}

// Get the positions of the other healers in the tank phase. Return none in the kite phase, when a
// bot doesn't have to stay near a healer.
std::vector<Position> SupremusMoveAwayFromFireAction::GetHealersToStayNear(Unit* supremus)
{
    std::vector<Position> healers;
    Group* group = bot->GetGroup();
    if (!supremus || IsSupremusKitePhase(supremus) || !group)
        return healers;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member != bot && member->IsAlive() && bot->IsInMap(member) &&
            PlayerbotAI::IsHeal(member))
        {
            healers.push_back(member->GetPosition());
        }
    }

    return healers;
}

bool SupremusMoveAwayFromFireAction::CanRunStraightTo(Position const& destination)
{
    float x = destination.GetPositionX();
    float y = destination.GetPositionY();
    float z = bot->GetMapWaterOrGroundLevel(x, y, bot->GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = bot->GetPositionZ();

    if (!bot->GetMap()->CanReachPositionAndGetValidCoords(bot, x, y, z, true, false))
        return false;

    // An incomplete path can cut the point short without counting as a collision.
    constexpr float truncationTolerance = 1.0f;
    return std::hypot(x - destination.GetPositionX(), y - destination.GetPositionY()) <=
        truncationTolerance;
}

// Step toward the target around the fire in the way. Each step turns only as far as it has to in
// order to stay clear of fire, and the bot waits if no step is clear. After a turn, it keeps to the
// same side for 2s so that it doesn't turn back and forth where two fires meet.
bool SupremusReachAroundFireAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* target = GetSupremusFireBlockedReachTarget(botAI);
    if (!target)
        return false;

    std::vector<SupremusHazard> const& hazards = GetSupremusHazards(botAI);
    float const aim = bot->GetAngle(target);
    constexpr float turnStep = static_cast<float>(M_PI) / 16.0f;

    auto const tryStep = [&](uint8 turns, int8 side)
    {
        float const angle = aim + side * turns * turnStep;
        float const x = bot->GetPositionX() + PATH_STEP_DISTANCE * std::cos(angle);
        float const y = bot->GetPositionY() + PATH_STEP_DISTANCE * std::sin(angle);
        if (IsInSupremusHazard(hazards, x, y, SupremusHazardZone::Safe))
            return false;

        float stepX;
        float stepY;
        float stepZ;
        if (!CanTakeStepTowards(bot, x, y, PATH_STEP_DISTANCE, stepX, stepY, stepZ))
            return false;

        if (!MoveTo(
                MAP_BLACK_TEMPLE, stepX, stepY, stepZ, false, false, false, false, priority, true,
                false))
        {
            return false;
        }

        if (turns > 0)
        {
            _lastSide = side;
            _lastStepMs = getMSTime();
        }

        return true;
    };

    constexpr uint8 turnsToSquare = 8; // 90°
    constexpr uint8 turnsToBehind = 16; // 180°

    constexpr uint32 sideMemoryMs = 2 * IN_MILLISECONDS;
    if (_lastStepMs && GetMSTimeDiffToNow(*_lastStepMs) < sideMemoryMs)
    {
        int8 const side = _lastSide;
        for (uint8 i = 0; i <= turnsToBehind; ++i)
        {
            if (tryStep(i, side))
                return true;
        }

        for (uint8 i = 1; i <= turnsToSquare; ++i)
        {
            if (tryStep(i, static_cast<int8>(-side)))
                return true;
        }

        return false;
    }

    if (tryStep(0, 1))
        return true;

    for (uint8 i = 1; i <= turnsToSquare; ++i)
    {
        if (tryStep(i, 1) || tryStep(i, -1))
            return true;
    }

    return false;
}

// Shade of Akama

// Channelers stand on a platform out of sight from below, and Attack refuses a target out of sight,
// so a bot follows the path toward its target until it can see it.
bool ShadeOfAkamaAttackAndMarkChannelersAndSorcerersAction::Execute(Event /*event*/)
{
    Unit* target = GetShadeOfAkamaKillTarget(botAI);
    if (!target)
        return false;

    if (IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE) && MarkTargetWithSkull(bot, target))
        return true;

    if (!ShouldFocusShadeOfAkamaAdds(bot))
        return false;

    if (!bot->IsWithinLOSInMap(target))
    {
        float stepX;
        float stepY;
        if (!GetPathStepTowardUnit(
                bot, target, SHADE_OF_AKAMA_ADD_APPROACH_STOP_DISTANCE, PATH_STEP_DISTANCE, stepX,
                stepY))
        {
            return false;
        }

        return MoveTo(
            MAP_BLACK_TEMPLE, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_COMBAT, true, false);
    }

    return AI_VALUE(Unit*, "current target") != target && Attack(target);
}

// Teron Gorefiend

// Spread ranged along an arc at the edge of the balcony, farthest from the Constructs.
bool TeronGorefiendPositionRangedOnBalconyAction::Execute(Event /*event*/)
{
    Group* group = bot->GetGroup();
    if (!group)
        return false;

    size_t count = 0;
    size_t botIndex = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !bot->IsInMap(member) || !GET_PLAYERBOT_AI(member) ||
            !PlayerbotAI::IsRanged(member))
        {
            continue;
        }

        if (member == bot)
            botIndex = count;

        ++count;
    }

    constexpr float arcStart = GOREFIEND_RANGED_ARC_CENTER - GOREFIEND_RANGED_ARC_SPAN / 2.0f;
    float const angle = count <= 1 ? GOREFIEND_RANGED_ARC_CENTER :
        arcStart + GOREFIEND_RANGED_ARC_SPAN * static_cast<float>(botIndex) /
            static_cast<float>(count - 1);

    float const targetX =
        GOREFIEND_TANK_POSITION.GetPositionX() + GOREFIEND_RANGED_ARC_RADIUS * std::cos(angle);
    float const targetY =
        GOREFIEND_TANK_POSITION.GetPositionY() + GOREFIEND_RANGED_ARC_RADIUS * std::sin(angle);

    if (bot->GetExactDist2d(targetX, targetY) <= BT_ARRIVAL_DISTANCE)
        return false;

    return MoveTo(
        MAP_BLACK_TEMPLE, targetX, targetY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool TeronGorefiendAvoidShadowOfDeathAction::Execute(Event /*event*/)
{
    uint32 const spellId = bot->getClass() == CLASS_HUNTER ?
        Id(BtSpells::SPELL_FEIGN_DEATH) : AI_VALUE2(uint32, "spell id", "vanish");

    return botAI->CanCastSpell(spellId, bot) && botAI->CastSpell(spellId, bot);
}

bool TeronGorefiendMoveToCornerToDieAction::Execute(Event /*event*/)
{
    Position const& position = GOREFIEND_DEATH_POSITION;
    if (bot->GetExactDist2d(position) <= BT_ARRIVAL_DISTANCE)
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(), bot->GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool TeronGorefiendDestroyShadowyConstructsAction::Execute(Event /*event*/)
{
    Unit* gorefiend = GetBtBoss(bot, BtBosses::DATA_TERON_GOREFIEND);
    if (!gorefiend)
        return false;

    Unit* spirit = bot->GetCharm();
    if (!spirit)
        return false;

    std::vector<Unit*> const constructs = GetConstructs();
    Unit* leadConstruct = GetLeadConstruct(gorefiend, constructs);
    if (!leadConstruct)
    {
        Unit* victim = gorefiend->GetVictim();
        if (victim && CastVengefulSpiritSpell(spirit, victim, Id(BtSpells::SPELL_SPIRIT_SHIELD)))
            return true;

        bool moving = false;
        if (!spirit->IsWithinMeleeRange(gorefiend))
        {
            MoveSpiritTowards(spirit, gorefiend, gorefiend->GetCombatReach());
            moving = true;
        }

        return CastVengefulSpiritSpell(
            spirit, gorefiend, Id(BtSpells::SPELL_SPIRIT_STRIKE)) || moving;
    }

    bool moving = false;
    if (spirit->GetExactDist2d(leadConstruct) > GOREFIEND_SPIRIT_AOE_DISTANCE)
    {
        constexpr float aoeMargin = 2.0f;
        MoveSpiritTowards(spirit, leadConstruct, GOREFIEND_SPIRIT_AOE_DISTANCE - aoeMargin);
        moving = true;
    }
    else if (CastVengefulSpiritSpell(spirit, leadConstruct, Id(BtSpells::SPELL_SPIRIT_VOLLEY)) ||
        CastVengefulSpiritSpell(spirit, leadConstruct, Id(BtSpells::SPELL_SPIRIT_CHAINS)))
    {
        return true;
    }

    return CastVengefulSpiritSpell(
        spirit, GetLanceTarget(gorefiend, constructs), Id(BtSpells::SPELL_SPIRIT_LANCE)) || moving;
}

// Move the spirit in a straight line to stopDistance from the target's center.
void TeronGorefiendDestroyShadowyConstructsAction::MoveSpiritTowards(
    Unit* spirit, Unit* target, float stopDistance) const
{
    float const distance = spirit->GetExactDist2d(target);
    float const moveDistance = distance - stopDistance;
    float const dX = target->GetPositionX() - spirit->GetPositionX();
    float const dY = target->GetPositionY() - spirit->GetPositionY();

    spirit->GetMotionMaster()->MovePoint(
        0, spirit->GetPositionX() + dX / distance * moveDistance,
        spirit->GetPositionY() + dY / distance * moveDistance, spirit->GetPositionZ());
}

std::vector<Unit*> TeronGorefiendDestroyShadowyConstructsAction::GetConstructs() const
{
    std::vector<Unit*> constructs;
    for (ObjectGuid const& guid : GetShadowyConstructGuids(bot))
    {
        Unit* construct = botAI->GetUnit(guid);
        if (construct && construct->IsAlive())
            constructs.push_back(construct);
    }

    return constructs;
}

Unit* TeronGorefiendDestroyShadowyConstructsAction::GetLeadConstruct(
    Unit* gorefiend, std::vector<Unit*> const& constructs) const
{
    Unit* leadConstruct = nullptr;
    float leadDistance = 0.0f;
    for (Unit* construct : constructs)
    {
        float const distance = gorefiend->GetExactDist2d(construct);
        if (!leadConstruct || distance < leadDistance)
        {
            leadConstruct = construct;
            leadDistance = distance;
        }
    }

    return leadConstruct;
}

// The goal is to keep the Constructs bunched up and take them down together. Lance breaks Chains,
// so while any are chained, Lance frees the one farthest from Teron. Otherwise, Lance targets the
// Construct nearest Teron among those within one Lance of damage (6175) of the highest HP. This
// spreads Lance's 9s slow across the Constructs.
Unit* TeronGorefiendDestroyShadowyConstructsAction::GetLanceTarget(
    Unit* gorefiend, std::vector<Unit*> const& constructs) const
{
    Unit* lanceTarget = nullptr;
    float lanceDistance = 0.0f;
    uint32 highestHealth = 0;
    for (Unit* construct : constructs)
    {
        highestHealth = std::max(highestHealth, construct->GetHealth());
        if (!construct->HasAura(Id(BtSpells::SPELL_SPIRIT_CHAINS)))
            continue;

        float const distance = gorefiend->GetExactDist2d(construct);
        if (!lanceTarget || distance > lanceDistance)
        {
            lanceTarget = construct;
            lanceDistance = distance;
        }
    }

    if (lanceTarget)
        return lanceTarget;

    for (Unit* construct : constructs)
    {
        if (construct->GetHealth() + GOREFIEND_SPIRIT_LANCE_MIN_DAMAGE <= highestHealth)
            continue;

        float const distance = gorefiend->GetExactDist2d(construct);
        if (!lanceTarget || distance < lanceDistance)
        {
            lanceTarget = construct;
            lanceDistance = distance;
        }
    }

    return lanceTarget;
}

// Gurtogg Bloodboil

bool GurtoggBloodboilRotateRangedGroupsAction::Execute(Event /*event*/)
{
    Position const& center = GetGurtoggBloodboilPosition(bot);
    if (IsInGurtoggRectangle(bot->GetPosition(), center))
        return false;

    Position const point = GetBotPointInGurtoggRectangle(bot, center);

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_BLACK_TEMPLE, point.GetPositionX(), point.GetPositionY(), point.GetPositionZ(), false,
        false, false, false, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool GurtoggBloodboilMeleeMoveBehindAction::Execute(Event /*event*/)
{
    Unit* gurtogg = GetBtBoss(bot, BtBosses::DATA_GURTOGG_BLOODBOIL);
    if (!gurtogg)
        return false;

    Player* felRageTarget = GetGurtoggFelRageTarget(gurtogg);
    if (!felRageTarget)
        return false;

    Position const position = GetGurtoggFelRageMeleePosition(bot, *gurtogg, *felRageTarget);
    return MoveTo(
        MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_FORCED, true, false);
}

// Step sideways off Gurtogg's line to the Fel Rage target, the axis of Arcing Smash, so a bot ahead
// of a moving Fel Rage target isn't pushed along in front of it.
bool GurtoggBloodboilRangedMoveOutOfFrontalConeAction::Execute(Event /*event*/)
{
    Unit* gurtogg = GetBtBoss(bot, BtBosses::DATA_GURTOGG_BLOODBOIL);
    if (!gurtogg)
        return false;

    Player* felRageTarget = GetGurtoggFelRageTarget(gurtogg);
    if (!felRageTarget)
        return false;

    float const axisAngle = gurtogg->GetAngle(felRageTarget);
    float const dX = bot->GetPositionX() - felRageTarget->GetPositionX();
    float const dY = bot->GetPositionY() - felRageTarget->GetPositionY();
    float const along = dX * std::cos(axisAngle) + dY * std::sin(axisAngle);
    float const across = -dX * std::sin(axisAngle) + dY * std::cos(axisAngle);

    float const distance = GURTOGG_FEL_RAGE_AVOID_DISTANCE + GURTOGG_FEL_RAGE_AVOID_MARGIN;
    float const side = across >= 0.0f ? 1.0f : -1.0f;
    float const targetAcross =
        side * std::sqrt(std::max(distance * distance - along * along, 0.0f));
    float const step = targetAcross - across;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_BLACK_TEMPLE, bot->GetPositionX() - step * std::sin(axisAngle),
        bot->GetPositionY() + step * std::cos(axisAngle), bot->GetPositionZ(), false, false,
        false, false, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool GurtoggBloodboilStopAttackingAction::Execute(Event /*event*/)
{
    Unit* gurtogg = GetBtBoss(bot, BtBosses::DATA_GURTOGG_BLOODBOIL);
    return gurtogg && StopAttackingTarget(bot, gurtogg);
}

// Reliquary of Souls

bool ReliquaryOfSoulsMisdirectToMainTankAction::Execute(Event /*event*/)
{
    Unit* essence = GetReliquaryMisdirectTarget(bot);
    if (!essence)
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank || !mainTank->IsAlive())
        return false;

    return MisdirectToTank(botAI, essence, mainTank);
}

bool ReliquaryOfSoulsAdjustDistanceFromSufferingAction::Execute(Event /*event*/)
{
    Unit* suffering = GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_SUFFERING);
    std::optional<float> const distance = GetSufferingMoveDistance(bot, suffering);
    if (!distance)
        return false;

    if (PlayerbotAI::IsRanged(bot))
    {
        constexpr uint32 minInterval = 0;
        return FleePosition(suffering->GetPosition(), *distance, minInterval);
    }

    float const angle = suffering->GetAngle(bot);
    float const x = suffering->GetPositionX() + *distance * std::cos(angle);
    float const y = suffering->GetPositionY() + *distance * std::sin(angle);

    return MoveTo(
        MAP_BLACK_TEMPLE, x, y, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);
}

bool ReliquaryOfSoulsHealersDpsSufferingAction::Execute(Event /*event*/)
{
    Unit* suffering = GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_SUFFERING);
    if (!suffering)
        return false;

    switch (bot->getClass())
    {
        case CLASS_DRUID:
        {
            if (bot->HasAura(Id(BtSpells::SPELL_TREE_OF_LIFE)))
            {
                bot->RemoveOwnedAura(
                    Id(BtSpells::SPELL_TREE_OF_LIFE), ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);
            }

            constexpr uint32 barkskin = Id(BtSpells::SPELL_BARKSKIN);
            if (botAI->CanCastSpell(barkskin, bot) && botAI->CastSpell(barkskin, bot))
                return true;

            return CastOnSuffering(suffering, "wrath");
        }
        case CLASS_PALADIN:
        {
            constexpr uint32 avengingWrath = Id(BtSpells::SPELL_AVENGING_WRATH);
            if (botAI->CanCastSpell(avengingWrath, bot) && botAI->CastSpell(avengingWrath, bot))
                return true;

            return CastOnSuffering(suffering, "exorcism") ||
                CastOnSuffering(suffering, "hammer of wrath") ||
                CastOnSuffering(suffering, "holy shock") ||
                CastOnSuffering(suffering, Id(BtSpells::SPELL_JUDGEMENT_OF_LIGHT));
        }
        case CLASS_PRIEST:
            return CastOnSuffering(suffering, "smite");
        case CLASS_SHAMAN:
        {
            return CastOnSuffering(suffering, "earth shock") ||
                CastOnSuffering(suffering, "chain lightning") ||
                CastOnSuffering(suffering, "lightning bolt");
        }
        default:
            return false;
    }
}

bool ReliquaryOfSoulsHealersDpsSufferingAction::CastOnSuffering(Unit* suffering, uint32 spellId)
{
    return IsInSpellReach(bot, suffering, spellId) && botAI->CanCastSpell(spellId, suffering) &&
        botAI->CastSpell(spellId, suffering);
}

bool ReliquaryOfSoulsHealersDpsSufferingAction::CastOnSuffering(Unit* suffering, char const* spell)
{
    return CastOnSuffering(suffering, AI_VALUE2(uint32, "spell id", spell));
}

bool ReliquaryOfSoulsSpellstealRuneShieldAction::Execute(Event /*event*/)
{
    Unit* desire = GetReliquaryEssence(bot, BtNpcs::NPC_ESSENCE_OF_DESIRE);
    if (!desire)
        return false;

    constexpr uint32 spellsteal = Id(BtSpells::SPELL_SPELLSTEAL);
    return IsInSpellReach(bot, desire, spellsteal) && botAI->CanCastSpell(spellsteal, desire) &&
        botAI->CastSpell(spellsteal, desire);
}

// Mother Shahraz

bool MotherShahrazTanksPositionBossAction::Execute(Event /*event*/)
{
    Unit* shahraz = GetBtBoss(bot, BtBosses::DATA_MOTHER_SHAHRAZ);
    if (!shahraz)
        return false;

    if (AI_VALUE(Unit*, "current target") != shahraz)
        return Attack(shahraz);

    Unit* victim = shahraz->GetVictim();
    if (!victim)
        return false;

    if (victim != bot)
    {
        if (bot->GetExactDist2d(victim) <= SHAHRAZ_ASSIST_TANK_DISTANCE)
            return false;

        return MoveTo(
            MAP_BLACK_TEMPLE, victim->GetPositionX(), victim->GetPositionY(), bot->GetPositionZ(),
            false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
    }

    Position const& tankPosition = SHAHRAZ_TANK_POSITION;
    Position const& transitionPosition = SHAHRAZ_TRANSITION_POSITION;

    float const distToTankPosition = bot->GetExactDist2d(tankPosition);
    if (distToTankPosition <= SHAHRAZ_TANK_POSITION_TOLERANCE)
    {
        FaceUnit(bot, shahraz);
        return false;
    }

    if (!bot->IsWithinMeleeRange(shahraz))
        return false;

    // Shahraz keeps running at a victim that moves before she has stopped.
    if (shahraz->isMoving())
        return false;

    // Within this distance of the tank position, the tank is past the transition position.
    float const finalLegDistance =
        transitionPosition.GetExactDist2d(tankPosition) + SHAHRAZ_TANK_POSITION_TOLERANCE;
    Position const& position = distToTankPosition <= finalLegDistance ?
        tankPosition : transitionPosition;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, position, SHAHRAZ_TANK_POSITION_TOLERANCE, shahraz, moveX, moveY, backwards))
    {
        return false;
    }

    float const dragDistance = CONTACT_DISTANCE + shahraz->GetCombatReach() +
        bot->GetCombatReach() + SHAHRAZ_DRAG_MARGIN;
    float const stepDistToShahraz = shahraz->GetExactDist2d(moveX, moveY);
    if (stepDistToShahraz > dragDistance)
    {
        float const ratio = dragDistance / stepDistToShahraz;
        float const shahrazX = shahraz->GetPositionX();
        float const shahrazY = shahraz->GetPositionY();
        moveX = shahrazX + (moveX - shahrazX) * ratio;
        moveY = shahrazY + (moveY - shahrazY) * ratio;
    }

    return MoveTo(
        MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

// The standard strategy is to stand under something that keeps you from flying too high from
// Sinister Beam to limit fall damage. Bots do not take fall damage, so the positioning is mostly
// for simulation.
bool MotherShahrazMoveUnderSouthStatueAction::Execute(Event /*event*/)
{
    Position const& position = SHAHRAZ_SOUTH_STATUE_POSITION;
    if (bot->GetExactDist2d(position) <= SHAHRAZ_SOUTH_STATUE_POSITION_TOLERANCE)
        return false;

    return MoveTo(
        MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool MotherShahrazMoveUnderNorthStatueAction::Execute(Event /*event*/)
{
    Position const& position = SHAHRAZ_NORTH_STATUE_POSITION;
    if (bot->GetExactDist2d(position) <= SHAHRAZ_NORTH_STATUE_POSITION_TOLERANCE)
        return false;

    return MoveTo(
        MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}

// Fatal Attraction ends on a player once nobody else who has it is within 25 yd. A bot picks its
// direction once and keeps it, stepping around anything in the way.
bool MotherShahrazBreakFatalAttractionAction::Execute(Event /*event*/)
{
    Aura const* fatalAttraction = bot->GetAura(Id(BtSpells::SPELL_FATAL_ATTRACTION));
    if (!fatalAttraction)
        return false;

    if (_debuffStart != fatalAttraction->GetApplyTime())
    {
        std::optional<float> const runAngle = PickRunAngle();
        if (!runAngle)
            return false;

        _debuffStart = fatalAttraction->GetApplyTime();
        _runAngle = *runAngle;

        // For realism, a reaction delay of 0.3 to 1s, counted from the teleport.
        constexpr uint32 minReactionMs = 300;
        constexpr uint32 maxReactionMs = 1000;
        uint32 const reactionMs = urand(minReactionMs, maxReactionMs);
        uint32 const elapsedMs = GetAuraElapsedMs(fatalAttraction);
        if (elapsedMs < reactionMs)
        {
            botAI->SetNextCheckDelay(reactionMs - elapsedMs);
            return true;
        }
    }

    constexpr float stepDistance = 5.0f;
    constexpr uint8 numCandidates = 9;
    constexpr float angleStep = static_cast<float>(M_PI) / 8.0f;
    for (uint8 i = 0; i < numCandidates; ++i)
    {
        int8 const side = (i % 2) ? 1 : -1;
        float const angle = _runAngle + side * ((i + 1) / 2) * angleStep;
        float const x = bot->GetPositionX() + std::cos(angle) * stepDistance;
        float const y = bot->GetPositionY() + std::sin(angle) * stepDistance;

        float stepX;
        float stepY;
        float stepZ;
        if (CanTakeStepTowards(bot, x, y, stepDistance, stepX, stepY, stepZ))
        {
            return MoveTo(
                MAP_BLACK_TEMPLE, stepX, stepY, stepZ, false, false, false, false,
                MovementPriority::MOVEMENT_FORCED, true, false);
        }
    }

    return false;
}

// A bot's direction depends on its place among the players with Fatal Attraction, sorted by GUID,
// so no two bots pick the same one. With two players, they go 90° to either side of straight away
// from the south statue, where ranged stand. With three, the first goes straight away, and the
// other two go 105° to either side. A wider angle would get them apart sooner, but would take them
// closer to ranged, and Fatal Attraction damages everybody within 15 yd of a player who has it.
std::optional<float> MotherShahrazBreakFatalAttractionAction::PickRunAngle()
{
    std::vector<Player*> const attractedPlayers = GetAttractedPlayers();
    if (attractedPlayers.size() < 2)
        return std::nullopt;

    auto const botIt = std::ranges::find(attractedPlayers, bot);
    if (botIt == attractedPlayers.end())
        return std::nullopt;

    constexpr float pi = static_cast<float>(M_PI);
    auto const index = std::distance(attractedPlayers.begin(), botIt);
    float const awayAngle = SHAHRAZ_SOUTH_STATUE_POSITION.GetAngle(bot);
    if (attractedPlayers.size() == 2)
        return awayAngle + (index == 0 ? pi / 2.0f : -pi / 2.0f);

    if (index == 0)
        return awayAngle;

    constexpr float sideTurn = pi * 7.0f / 12.0f; // 105°
    return awayAngle + (index == 1 ? sideTurn : -sideTurn);
}

std::vector<Player*> MotherShahrazBreakFatalAttractionAction::GetAttractedPlayers()
{
    std::vector<Player*> attractedPlayers;
    Group* group = bot->GetGroup();
    if (!group)
        return attractedPlayers;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && bot->IsInMap(member) &&
            member->HasAura(Id(BtSpells::SPELL_FATAL_ATTRACTION)))
        {
            attractedPlayers.push_back(member);
        }
    }

    std::ranges::sort(attractedPlayers, [](Player* first, Player* second)
    {
        return first->GetGUID() < second->GetGUID();
    });

    return attractedPlayers;
}

// Illidari Council

// Hunter bots in group order: the first, and any after the fourth, misdirect Zerevor to the mage
// tank; the second, Malande to the first assist tank; the third, Gathios to the main tank; and the
// fourth, Veras to the second assist tank.
bool IllidariCouncilMisdirectToTanksAction::Execute(Event /*event*/)
{
    BtNpcs councilMember = BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR;
    Player* tank = nullptr;
    switch (GetHunterBotIndex(bot))
    {
        case 1:
            councilMember = BtNpcs::NPC_LADY_MALANDE;
            tank = GetGroupAssistTank(bot, 0);
            break;
        case 2:
            councilMember = BtNpcs::NPC_GATHIOS_THE_SHATTERER;
            tank = GetGroupMainTank(bot);
            break;
        case 3:
            councilMember = BtNpcs::NPC_VERAS_DARKSHADOW;
            tank = GetGroupAssistTank(bot, 1);
            break;
        default:
            tank = GetZerevorMageTank(bot);
            break;
    }

    return tank && MisdirectToTank(botAI, GetIllidariCouncilMember(bot, councilMember), tank);
}

bool IllidariCouncilMainTankPositionGathiosAction::Execute(Event /*event*/)
{
    Unit* gathios = GetIllidariCouncilMember(bot, BtNpcs::NPC_GATHIOS_THE_SHATTERER);
    if (!gathios)
        return false;

    if (AI_VALUE(Unit*, "current target") != gathios)
        return Attack(gathios);

    if (gathios->GetVictim() != bot || !bot->IsWithinMeleeRange(gathios))
        return false;

    if (bot->GetExactDist2d(GATHIOS_TANK_POSITIONS[_tankStep]) <= BT_ARRIVAL_DISTANCE &&
        HasDangerousCouncilAura(bot))
    {
        _tankStep = (_tankStep + 1) % GATHIOS_TANK_POSITIONS.size();
    }

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, GATHIOS_TANK_POSITIONS[_tankStep], BT_ARRIVAL_DISTANCE, gathios, moveX, moveY,
            backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool IllidariCouncilInterruptCircleOfHealingAction::Execute(Event /*event*/)
{
    Unit* malande = GetIllidariCouncilMember(bot, BtNpcs::NPC_LADY_MALANDE);
    if (!malande)
        return false;

    switch (bot->getClass())
    {
        case CLASS_DEATH_KNIGHT:
            return CastInterrupt(malande, Id(BtSpells::SPELL_MIND_FREEZE));
        case CLASS_MAGE:
        {
            constexpr uint32 counterspell = Id(BtSpells::SPELL_COUNTERSPELL);
            if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) &&
                !bot->GetSpellHistory()->HasCooldown(counterspell) &&
                IsInSpellReach(bot, malande, counterspell))
            {
                bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
                return true;
            }

            return CastInterrupt(malande, counterspell);
        }
        case CLASS_ROGUE:
            return CastInterrupt(malande, Id(BtSpells::SPELL_KICK));
        case CLASS_SHAMAN:
            return CastInterrupt(malande, Id(BtSpells::SPELL_WIND_SHEAR));
        case CLASS_WARLOCK:
        {
            Pet* pet = bot->GetPet();
            uint32 const spellLock = GetReadySpellLock(pet, malande);
            return spellLock && pet->CastSpell(malande, spellLock, false) == SPELL_CAST_OK;
        }
        case CLASS_WARRIOR:
            return CastWarriorInterrupt(malande);
        default:
            return false;
    }
}

bool IllidariCouncilInterruptCircleOfHealingAction::CastInterrupt(Unit* malande, uint32 spellId)
{
    return IsInSpellReach(bot, malande, spellId) && botAI->CanCastSpell(spellId, malande) &&
        botAI->CastSpell(spellId, malande);
}

// Pummel requires Berserker Stance. This makes arms warriors stance change, which keeps 10 rage
// from Stance Mastery (Pummel's cost), allowing Pummel to be cast on the next tick.
bool IllidariCouncilInterruptCircleOfHealingAction::CastWarriorInterrupt(Unit* malande)
{
    constexpr uint32 pummel = Id(BtSpells::SPELL_PUMMEL);
    if (bot->GetShapeshiftForm() == FORM_BERSERKERSTANCE)
        return CastInterrupt(malande, pummel);

    if (CastInterrupt(malande, Id(BtSpells::SPELL_SHIELD_BASH)))
        return true;

    if (PlayerbotAI::IsTank(bot))
        return false;

    constexpr uint32 pummelRageCost = 100; // 10 rage
    if (!bot->HasSpell(pummel) || bot->GetSpellHistory()->HasCooldown(pummel) ||
        bot->GetPower(POWER_RAGE) < pummelRageCost || !IsInSpellReach(bot, malande, pummel))
    {
        return false;
    }

    uint32 const berserkerStance = Id(BtSpells::SPELL_BERSERKER_STANCE);
    return botAI->CanCastSpell(berserkerStance, bot) && botAI->CastSpell(berserkerStance, bot);
}

bool IllidariCouncilFirstAssistTankFocusMalandeAction::Execute(Event /*event*/)
{
    IllidariCouncilMembers const members = GetIllidariCouncilMembers(bot);
    Unit* malande = members.malande;
    if (!malande)
        return false;

    if (AI_VALUE(Unit*, "current target") != malande)
        return Attack(malande);

    if (!HasDangerousCouncilAura(bot) || !bot->IsWithinMeleeRange(malande) ||
        !IsInCouncilPatch(*bot, members.gathios, members.zerevor, COUNCIL_PATCH_MARGIN))
    {
        return false;
    }

    Position destination;
    if (!FindMalandeTankPosition(bot, malande, members.gathios, members.zerevor, destination))
        return false;

    return MoveTo(
        MAP_BLACK_TEMPLE, destination.GetPositionX(), destination.GetPositionY(),
        destination.GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_COMBAT,
        true, false);
}

bool IllidariCouncilSecondAssistTankPositionVerasAction::Execute(Event /*event*/)
{
    Unit* veras = GetIllidariCouncilMember(bot, BtNpcs::NPC_VERAS_DARKSHADOW);
    if (!veras)
        return false;

    if (AI_VALUE(Unit*, "current target") != veras)
        return Attack(veras);

    if (veras->GetVictim() != bot)
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank)
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, mainTank->GetPosition(), BT_ARRIVAL_DISTANCE, veras, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool IllidariCouncilMageTankPositionZerevorAction::Execute(Event /*event*/)
{
    Unit* zerevor = GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR);
    if (!zerevor)
        return false;

    // Warrior bots don't cast Vigilance on the mage tank during the fight, but the mage tank could
    // still have it from before the pull.
    bot->RemoveOwnedAura(
        Id(BtSpells::SPELL_VIGILANCE), ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);

    if (AI_VALUE(Unit*, "current target") != zerevor && Attack(zerevor))
        return true;

    // Finish Evocation before moving, even in a Blizzard, Flamestrike, or Consecration (see
    // EVOCATION_MIN_DAMPEN_MAGIC_MS).
    Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (channel && channel->m_spellInfo->Id == Id(BtSpells::SPELL_EVOCATION))
        return false;

    // The mage tank needs Dampen Magic to survive Zerevor, so stealing it is top priority if the
    // mage has the mana. A custom move is needed since CanCastSpell does not reject a target out of
    // range.
    constexpr uint32 spellsteal = Id(BtSpells::SPELL_SPELLSTEAL);
    if (zerevor->HasAura(Id(BtSpells::SPELL_ZEREVOR_DAMPEN_MAGIC)) &&
        static_cast<int32>(bot->GetPower(POWER_MANA)) >= GetSpellCost(bot, spellsteal))
    {
        if (!IsInSpellReach(bot, zerevor, spellsteal))
        {
            float stepX;
            float stepY;
            if (GetPathStepTowardUnit(
                    bot, zerevor, SPELLSTEAL_RANGE, PATH_STEP_DISTANCE, stepX, stepY))
            {
                bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
                return MoveTo(
                    MAP_BLACK_TEMPLE, stepX, stepY, bot->GetPositionZ(), false, false, false, false,
                    MovementPriority::MOVEMENT_COMBAT, true, false);
            }
        }
        else if (botAI->CanCastSpell(spellsteal, zerevor) &&
            botAI->CastSpell(spellsteal, zerevor))
        {
            return true;
        }
    }

    if (zerevor->GetVictim() != bot)
        return false;

    if (bot->GetExactDist2d(ZEREVOR_TANK_POSITIONS[_tankStep]) <= BT_ARRIVAL_DISTANCE &&
        HasDangerousCouncilAura(bot))
    {
        _tankStep = (_tankStep + 1) % ZEREVOR_TANK_POSITIONS.size();
    }

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, ZEREVOR_TANK_POSITIONS[_tankStep], BT_ARRIVAL_DISTANCE, nullptr, moveX, moveY,
            backwards))
    {
        return false;
    }

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool IllidariCouncilPositionMageTankHealerAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Player* mageTank = GetZerevorMageTank(bot);
    Unit* zerevor = GetIllidariCouncilMember(bot, BtNpcs::NPC_HIGH_NETHERMANCER_ZEREVOR);
    if (!mageTank || !zerevor)
        return false;

    Position destination;
    if (FindMageTankHealerPosition(bot, mageTank, zerevor, destination))
    {
        return MoveTo(
            MAP_BLACK_TEMPLE, destination.GetPositionX(), destination.GetPositionY(),
            destination.GetPositionZ(), false, false, false, false, priority, true, false);
    }

    float stepX;
    float stepY;
    if (!GetPathStepTowardUnit(
            bot, mageTank, MAGE_TANK_HEALER_STEP_STOP_DISTANCE, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    return MoveTo(
        MAP_BLACK_TEMPLE, stepX, stepY, bot->GetPositionZ(), false, false, false, false, priority,
        true, false);
}

bool IllidariCouncilHealMageTankAction::Execute(Event /*event*/)
{
    Player* mageTank = GetZerevorMageTank(bot);
    if (!mageTank)
        return false;

    auto const castHeal = [&](char const* name)
    {
        uint32 const spellId = AI_VALUE2(uint32, "spell id", name);
        return IsInSpellReach(bot, mageTank, spellId) &&
            botAI->CanCastSpell(spellId, mageTank) && botAI->CastSpell(spellId, mageTank);
    };

    // Each class uses its main single-target heal with a cast time. Druids use Regrowth because
    // they don't get Nourish until level 80. They don't use Healing Touch because it sucks.
    switch (bot->getClass())
    {
        case CLASS_DRUID:
            // Casting Regrowth again would waste what's left of the first one, so try Swiftmend.
            return (botAI->HasAura("regrowth", mageTank) && castHeal("swiftmend")) ||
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

bool IllidariCouncilPositionToInterruptMalandeAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Position destination;
    if (!FindMalandeInterruptPosition(botAI, GetIllidariCouncilMembers(bot), destination))
        return false;

    // No arrival distance is needed because it is built into the trigger.
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(bot, destination, 0.0f, nullptr, moveX, moveY, backwards))
        return false;

    return MoveTo(
        MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false, priority,
        true, backwards);
}

bool IllidariCouncilNonTanksAvoidZerevorAction::Execute(Event /*event*/)
{
    IllidariCouncilMembers const members = GetIllidariCouncilMembers(bot);
    Position destination;
    if (!FindZerevorAvoidPosition(bot, members.gathios, members.zerevor, destination))
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, destination, BT_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
    {
        return false;
    }

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, backwards);
}

bool IllidariCouncilMoveAroundZerevorAction::Execute(Event /*event*/)
{
    Position destination;
    if (!FindWayAroundZerevor(botAI, GetIllidariCouncilMembers(bot), destination))
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(bot, destination, 0.0f, nullptr, moveX, moveY, backwards))
        return false;

    return MoveTo(
        MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool IllidariCouncilSetPetStanceAction::Execute(Event /*event*/)
{
    return SetMinionStancesForHold(
        bot, IsIllidariCouncilPetHoldActive(bot), _previousReactStates);
}

bool IllidariCouncilSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}

bool IllidariCouncilCommandPetTargetAction::Execute(Event /*event*/)
{
    Guardian* pet = bot->GetGuardianPet();
    Unit* target = GetCouncilPetTarget(botAI, pet);
    return target && CommandPetAttack(pet, target);
}

bool IllidariCouncilAssignDpsTargetsAction::Execute(Event /*event*/)
{
    IllidariCouncilMembers const members = GetIllidariCouncilMembers(bot);
    Unit* gathios = members.gathios;
    Unit* malande = members.malande;
    Unit* zerevor = members.zerevor;
    if (!gathios || !malande || !zerevor)
        return false;

    Unit* veras = IsVerasVanished(members.veras) ? nullptr : members.veras;

    bool const isCaster = PlayerbotAI::IsCaster(bot);
    uint32 const immunity = isCaster ? Id(BtSpells::SPELL_GATHIOS_SPELL_WARDING) :
        Id(BtSpells::SPELL_GATHIOS_BLESSING_OF_PROTECTION);

    Unit* target = nullptr;
    if (IsMageTankHealer(bot))
    {
        target = zerevor;
    }
    else if (isCaster)
    {
        // Casters prefer Gathios because Veras has spell resistance. But switch off any target that
        // becomes temporarily immune.
        if (!gathios->HasAura(immunity))
            target = gathios;
        else if (veras && !veras->HasAura(immunity))
            target = veras;
        else if (!malande->HasAura(immunity))
            target = malande;
    }
    else if (ShouldAttackMalande(malande, gathios, zerevor))
    {
        // Rogues, warriors, DKs, and enhancement shamans attack Malande for interrupt duty. Rogues
        // and warriors switch off when she has Blessing of Protection; DKs and shamans stay since
        // their interrupts still work. Everybody switches off when she is in a hazard patch or too
        // close to Zerevor.
        target = malande;
    }
    // Everybody else (hunters, cats, retribution paladins, unassigned bears and paladin tanks, and
    // melee that switched off Malande) attacks Veras if he is present and not immune. Otherwise,
    // they attack Gathios.
    else if (veras && !veras->HasAura(immunity))
    {
        target = veras;
    }
    else if (!gathios->HasAura(immunity))
    {
        target = gathios;
    }

    if (!target || AI_VALUE(Unit*, "current target") == target)
        return false;

    // Select a target without attacking while the DPS hold is active.
    return IsIllidariCouncilDpsHoldActive(bot) ? SelectTarget(botAI, target) : Attack(target);
}

bool IllidariCouncilAssignDpsTargetsAction::ShouldAttackMalande(
    Unit* malande, Unit* gathios, Unit* zerevor)
{
    if (IsMalandeUnsafeForMelee(malande, gathios, zerevor))
        return false;

    // Melee can't move to Malande this close to Zerevor, so only those already on her stay.
    if (IsTooCloseToZerevorForMelee(bot, malande, zerevor) && !bot->IsWithinMeleeRange(malande))
        return false;

    switch (bot->getClass())
    {
        case CLASS_ROGUE:
        case CLASS_WARRIOR:
            return !malande->HasAura(Id(BtSpells::SPELL_GATHIOS_BLESSING_OF_PROTECTION));
        case CLASS_DEATH_KNIGHT:
        case CLASS_SHAMAN:
            return true;
        default:
            return false;
    }
}

bool IllidariCouncilManageDpsTimerAction::Execute(Event /*event*/)
{
    return EmplaceIfUnset(BtState(bot->GetInstanceId()).councilDpsWaitStartMs, getMSTime());
}

bool IllidariCouncilAnnounceClassRolesAction::Execute(Event /*event*/)
{
    return UpdateIllidariCouncilClassRoleAnnouncement(botAI);
}

bool IllidariCouncilAnnounceClassRolesAction::isUseful()
{
    return IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE);
}

// Illidan Stormrage <The Betrayer>

// The main tank waits at its pull position, facing Illidan. Everyone else waits on the grate.
bool IllidanStormragePositionOnGrateDuringSpeechAction::Execute(Event /*event*/)
{
    if (!IsIllidanTank(bot))
    {
        return MoveInside(
            MAP_BLACK_TEMPLE, ILLIDAN_GRATE_CENTER.GetPositionX(),
            ILLIDAN_GRATE_CENTER.GetPositionY(), ILLIDAN_GRATE_CENTER.GetPositionZ(),
            ILLIDAN_POSITION_TOLERANCE, MovementPriority::MOVEMENT_COMBAT);
    }

    Position const& position = ILLIDAN_PULL_TANK_POSITION;
    if (bot->GetExactDist2d(position) <= ILLIDAN_POSITION_TOLERANCE)
    {
        FaceUnit(bot, GetLivingIllidanUnit(bot, BtNpcs::NPC_ILLIDAN_STORMRAGE));
        return false;
    }

    return MoveTo(
        MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}

// Hunters misdirect onto the main tank at phase 1 start and each phase 3 and 5 start, and onto the
// warlock tank in Demon Form. During phase 2, the second hunter bot in group order misdirects the
// West Flame, and the first and any others misdirect the East Flame (which is killed first).
bool IllidanStormrageMisdirectToTanksAction::Execute(Event /*event*/)
{
    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    if (IsIllidanHumanoid(phase))
        return MisdirectToTank(botAI, illidan, GetGroupMainTank(bot));

    if (phase == IllidanPhase::Flying)
        return TryMisdirectToFlameTanks();

    return phase == IllidanPhase::Demon && TryMisdirectToWarlockTank(illidan);
}

bool IllidanStormrageMisdirectToTanksAction::TryMisdirectToFlameTanks()
{
    // Each hunter acts as soon as its own Flame is up.
    bool const isEast = GetHunterBotIndex(bot) != 1;
    auto const [eastFlame, westFlame] = GetFlamesOfAzzinoth(bot);
    Unit* flame = isEast ? eastFlame : westFlame;
    if (!flame || flame->GetHealthPct() <= BOSS_ENGAGED_HEALTH_PCT)
        return false;

    uint8 const flameTankIndex = isEast ?
        ILLIDAN_EAST_FLAME_TANK_INDEX : ILLIDAN_WEST_FLAME_TANK_INDEX;
    return MisdirectToTank(botAI, flame, GetGroupAssistTank(bot, flameTankIndex));
}

bool IllidanStormrageMisdirectToTanksAction::TryMisdirectToWarlockTank(Unit* illidan)
{
    if (GetIllidanHoldWindow(illidan) == IllidanDpsHold::DemonFormNoPush)
        return false;

    return MisdirectToTank(botAI, illidan, GetIllidanWarlockTank(bot));
}

// The main tank's movements are constructed around the core's chase rules in order to position
// Illidan (unlike typical boss strategy tank movements, which focus on positioning the tank as a
// proxy for the boss's position).
bool IllidanStormrageMainTankRepositionBossAction::Execute(Event /*event*/)
{
    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    bool const isHumanoid = IsIllidanHumanoid(phase);
    if (isHumanoid && AI_VALUE(Unit*, "current target") != illidan)
        return Attack(illidan);

    BtInstanceState const* state = FindBtState(illidan->GetInstanceId());
    std::optional<uint32> const phaseStartMs = state ? state->illidanPhaseStartMs : std::nullopt;
    if (phaseStartMs != _phaseStartMs)
    {
        _phaseStartMs = phaseStartMs;
        // At a phase change, a step cut short by Demon Form or Maiev's arrival is kept, so the tank
        // finishes it in the next humanoid phase rather than settling on the Flame Crash that
        // started it.
        IllidanPhase const before = GetIllidanPhaseBefore(illidan, phase);
        bool const isStep = _lead == IllidanTankLead::Step || _lead == IllidanTankLead::StepAgain;
        bool const keepsStep = isStep && IsIllidanShortOfLead(*illidan) &&
            (phase == IllidanPhase::Demon || before == IllidanPhase::Demon ||
             before == IllidanPhase::MaievArrival);
        if (!keepsStep)
            _lead = IllidanTankLead::None;
    }

    bool const isMoveIn = phase == IllidanPhase::Demon &&
        IsIllidanDemonFormEnding(illidan, ILLIDAN_MAIN_TANK_MOVE_IN_MS);
    Position position;
    if (phase == IllidanPhase::Landing)
    {
        position = ILLIDAN_LANDING_TANK_POSITION;
    }
    else if (phase == IllidanPhase::MaievArrival)
    {
        // Shadow Prison does not wipe threat, but Illidan ignores each player's threat until that
        // player causes threat again after it ends. One hit brings back all of the main tank's
        // threat, so the main tank hits him before moving.
        if (bot->GetVictim() == illidan && bot->IsWithinMeleeRange(illidan) &&
            !IsOnlineOnIllidanThreatList(illidan, bot))
        {
            FaceUnit(bot, illidan);
            return false;
        }

        float const radius = std::max(
            0.0f, illidan->GetExactDist2d(ILLIDAN_GRATE_CENTER) - ILLIDAN_MAIEV_SCENE_TANK_OFFSET);
        position = GetRingPoint(GetGrateAngle(*illidan), radius);
    }
    else if (phase == IllidanPhase::Demon)
    {
        if (isMoveIn && (AI_VALUE(Unit*, "current target") || bot->GetVictim()))
            StandDown(botAI);

        if (!FindDemonFormPosition(illidan, isMoveIn, position))
            return false;
    }
    else if (illidan->GetVictim() == bot && !DoIllidanTanksHaveAggro(bot, illidan, phase))
    {
        FaceUnit(bot, illidan);
        return false;
    }
    else if (illidan->GetVictim() != bot || !UpdateRingLead(illidan, phase, position))
    {
        return false;
    }

    if (isHumanoid)
        RouteRoundIllidan(*illidan, position);

    if (bot->GetExactDist2d(position) <= ILLIDAN_POSITION_TOLERANCE)
    {
        FaceUnit(bot, illidan);
        return false;
    }

    // In Demon Form, the move to its melee slot also steps to allow the main tank to move from a
    // dead Shadow Demon to the next to attack without returning to the slot.
    bool const isStepped = isHumanoid || (phase == IllidanPhase::Demon && !isMoveIn);
    if (!isStepped)
    {
        return MoveTo(
            MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(),
            position.GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_FORCED,
            true, false);
    }

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, position, ILLIDAN_POSITION_TOLERANCE, illidan, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, backwards);
}

// The main tank behaves the same as other melee during Demon Form until it moves in to prepare for
// the next humanoid phase. Return false if it is attacking an add before then.
bool IllidanStormrageMainTankRepositionBossAction::FindDemonFormPosition(
    Unit* illidan, bool isMoveIn, Position& position)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!isMoveIn && target && target->IsAlive() && IsIllidanAdd(target))
        return false;

    DemonFormLayout const layout = GetDemonFormLayout(*illidan);
    if (IsIllidanDemonFormEnding(illidan, ILLIDAN_MAIN_TANK_STEP_IN_MS))
    {
        position = layout.mainTankStepInPosition;
        return true;
    }

    if (isMoveIn)
    {
        position = layout.mainTankPickupPosition;
        return true;
    }

    int32 const slot = GetIllidanMeleeIndex(bot, layout.meleeSlots.size());
    if (slot < 0)
        return false;

    position = layout.meleeSlots[static_cast<size_t>(slot)];
    return true;
}

// Start, continue, or end a lead, which is a move by the main tank to make Illidan follow it (see
// IllidanTankLead for each kind). Set the position the main tank should move to, or return false if
// it should stay where it is.
bool IllidanStormrageMainTankRepositionBossAction::UpdateRingLead(
    Unit* illidan, IllidanPhase phase, Position& position)
{
    StartRingLead(illidan, phase);

    bool const isLeading = _lead != IllidanTankLead::None;
    if (isLeading && bot->GetExactDist2d(_leadPosition) > ILLIDAN_POSITION_TOLERANCE)
    {
        position = _leadPosition;
        return true;
    }

    // Where Illidan ends up depends on when the main tank stops, so no destination is chosen while
    // he is still moving.
    if (illidan->isMoving())
        return false;

    // A cast (Draw Soul often follows a Flame Crash) holds Illidan in place. He follows the tank to
    // the lead point once it ends, so the tank waits there for him.
    if (isLeading && illidan->IsNonMeleeSpellCast(false))
        return false;

    // If a cast stopped Illidan from following the tank, he came only part of the way and stopped
    // short of the lead point. Lead the same step again from where he stands now.
    if (_lead == IllidanTankLead::Step && IsIllidanShortOfLead(*illidan))
    {
        _leadPosition = GetRingPoint(
            GetGrateAngle(*illidan) + ILLIDAN_RING_LEAD_ANGLE, ILLIDAN_RING_RADIUS);
        _lead = IllidanTankLead::StepAgain;
        position = _leadPosition;
        return true;
    }

    // The final position after a single sequence of steps is outward of wherever Illidan stopped.
    // With the main tank within Illidan's combat reach at this time, the purpose is just to turn
    // him away from the raid.
    _lead = IllidanTankLead::None;
    position = GetIllidanSettlePosition(*illidan);
    return true;
}

void IllidanStormrageMainTankRepositionBossAction::StartRingLead(
    Unit* illidan, IllidanPhase phase)
{
    std::list<Creature*> flameCrashes;
    bot->GetCreatureListWithEntryInGrid(
        flameCrashes, Id(BtNpcs::NPC_FLAME_CRASH), ILLIDAN_FLAME_CRASH_ON_TANK_DISTANCE);
    Creature* flameCrash = nullptr;
    for (Creature* creature : flameCrashes)
    {
        if (creature->IsAlive() &&
            bot->GetExactDist2d(creature) <= ILLIDAN_FLAME_CRASH_ON_TANK_DISTANCE &&
            (!flameCrash || flameCrash->GetGUID() < creature->GetGUID()))
        {
            flameCrash = creature;
        }
    }

    if (flameCrash && _lastFlameCrash < flameCrash->GetGUID())
    {
        _lastFlameCrash = flameCrash->GetGUID();
        _leadPosition = GetRingPoint(
            GetGrateAngle(*illidan) + ILLIDAN_RING_LEAD_ANGLE, ILLIDAN_RING_RADIUS);
        _lead = IllidanTankLead::Step;
    }
    else if (_lead == IllidanTankLead::None &&
        illidan->GetExactDist2d(ILLIDAN_GRATE_CENTER) < ILLIDAN_PICKUP_DISTANCE)
    {
        bool const isAfterLanding = GetIllidanPhaseBefore(illidan, phase) == IllidanPhase::Landing;
        float const leadAngle = isAfterLanding ? ILLIDAN_LANDING_LEAD_ANGLE : GetGrateAngle(*bot);
        _leadPosition = GetRingPoint(leadAngle, ILLIDAN_PICKUP_LEAD_RADIUS);
        _lead = IllidanTankLead::Pickup;
    }
    else if (_lead == IllidanTankLead::None && phase == IllidanPhase::Initial &&
        _phaseStartMs && !_isOpeningLeadDone && _lastFlameCrash.IsEmpty() &&
        IsIllidanPhaseStartWithin(*illidan, phase, ILLIDAN_OPENING_LEAD_MS))
    {
        _isOpeningLeadDone = true;
        _leadPosition = GetRingPoint(ILLIDAN_OPENING_LEAD_ANGLE, ILLIDAN_OPENING_LEAD_RADIUS);
        _lead = IllidanTankLead::Opening;
    }
}

// Return true if Illidan moved less than ILLIDAN_RING_SHORT_STEP_ANGLE of the step. If the angle
// left is 180° or more, he is past the lead point.
bool IllidanStormrageMainTankRepositionBossAction::IsIllidanShortOfLead(Unit& illidan)
{
    float const angleLeft =
        Position::NormalizeOrientation(GetGrateAngle(_leadPosition) - GetGrateAngle(illidan));
    return angleLeft > ILLIDAN_RING_LEAD_ANGLE - ILLIDAN_RING_SHORT_STEP_ANGLE &&
        angleLeft < static_cast<float>(M_PI);
}

// See comments to ILLIDAN_BACK_OFF_DISTANCE and ILLIDAN_ROUND_STEP_ANGLE in BTHelpers.h.
void IllidanStormrageMainTankRepositionBossAction::RouteRoundIllidan(
    Unit& illidan, Position& position)
{
    if (illidan.GetExactDist2d(bot) < ILLIDAN_BACK_OFF_DISTANCE ||
        illidan.GetExactDist2d(position) < ILLIDAN_BACK_OFF_DISTANCE)
    {
        return;
    }

    if (bot->GetExactDist2d(position) < ILLIDAN_MIN_SEGMENT_LENGTH)
        return;

    Position const closest =
        GetClosestPointOnSegment(bot->GetPosition(), position, illidan.GetPosition());
    if (illidan.GetExactDist2d(closest) >= ILLIDAN_BACK_OFF_DISTANCE)
        return;

    float const botAngle = illidan.GetAngle(bot);
    float const turn = Position::NormalizeOrientation(illidan.GetAngle(&position) - botAngle);
    float const step = turn <= static_cast<float>(M_PI) ?
        ILLIDAN_ROUND_STEP_ANGLE : -ILLIDAN_ROUND_STEP_ANGLE;
    float const angle = botAngle + step;
    position.Relocate(
        illidan.GetPositionX() + ILLIDAN_TANK_OFFSET * std::cos(angle),
        illidan.GetPositionY() + ILLIDAN_TANK_OFFSET * std::sin(angle), bot->GetPositionZ());
}

bool IllidanStormrageIsolateBotWithInfectionAction::Execute(Event /*event*/)
{
    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    Position const position =
        GetIllidanRecordedInfectionPosition(bot, *illidan, GetIllidanPhase(illidan));
    float moveX;
    float moveY;
    bool backwards;
    if (GetStepToPosition(
            bot, position, ILLIDAN_POSITION_TOLERANCE, nullptr, moveX, moveY, backwards))
    {
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        return MoveTo(
            MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, backwards);
    }

    if (!IsIllidanTrapHunterOnDuty(bot))
        return false;

    return HunterSetFrostTrap();
}

// Return true even if the cast fails, so the hunter stays at the infection position while it waits
// for the global cooldown.
bool IllidanStormrageIsolateBotWithInfectionAction::HunterSetFrostTrap()
{
    uint32 const frostTrap = Id(BtSpells::SPELL_FROST_TRAP);
    if (!botAI->CanCastSpell(frostTrap, bot) || !botAI->CastSpell(frostTrap, bot))
        return true;

    // With the trap down the job is done, so a cooldown cut short (e.g., due to Readiness) does not
    // send the hunter back to drop a second trap.
    if (auto& infections = BtState(bot->GetInstanceId()).illidanInfections)
    {
        for (auto& [infected, infection] : *infections)
        {
            if (infection.hunterGuid == bot->GetGUID())
                infection.hunterGuid.Clear();
        }
    }

    return true;
}

// Record each new infection while there is an infection position, look for a trap hunter until one
// is ready, and drop an entry once its infection is gone. The infection position is fixed when an
// infection is recorded, so it doesn't move with Illidan in the middle of an infection, but it does
// move counterclockwise between infections as Illidan does.
bool IllidanStormrageTrackInfectionsAction::Execute(Event /*event*/)
{
    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    auto const& infectedGuids =
        context->GetValue<GuidVector>("illidan stormrage infected players")->RefGet();
    IllidanPhase const phase = GetIllidanPhase(illidan);
    bool const hasInfectionPosition =
        phase != IllidanPhase::MaievArrival && phase != IllidanPhase::Flying;
    if (!FindIllidanInfections(bot->GetInstanceId()) &&
        (infectedGuids.empty() || !hasInfectionPosition))
    {
        return false;
    }

    std::optional<std::unordered_map<ObjectGuid, IllidanInfection>>& infectionsField =
        BtState(bot->GetInstanceId()).illidanInfections;

    EmplaceIfUnset(infectionsField, std::unordered_map<ObjectGuid, IllidanInfection>());
    auto& infections = *infectionsField;
    std::erase_if(
        infections,
        [&infectedGuids](auto const& entry)
        {
            return std::ranges::find(infectedGuids, entry.first) == infectedGuids.end();
        });

    if (hasInfectionPosition)
    {
        for (ObjectGuid const& infectedGuid : infectedGuids)
        {
            if (infections.contains(infectedGuid))
                continue;

            IllidanInfection infection;
            if (infections.empty())
                infection.position = GetIllidanInfectionPosition(*illidan, phase);
            else
                infection.position = infections.begin()->second.position;

            infections.emplace(infectedGuid, infection);
        }

        for (auto& [infectedGuid, infection] : infections)
        {
            Player* player = ObjectAccessor::GetPlayer(*bot, infectedGuid);
            if (!infection.hunterGuid.IsEmpty() &&
                (IsExemptFromIllidanInfectionRun(illidan, player) ||
                 !IsIllidanTrapHunterReady(ObjectAccessor::GetPlayer(*bot, infection.hunterGuid))))
            {
                infection.hunterGuid.Clear();
                infection.isTrapAssigned = false;
            }

            if (infection.isTrapAssigned)
                continue;

            // The traps are used only for primary infections. Due to the trap cooldown, it is not
            // practical to trap for secondary infections. If all goes well, there should be none.
            if (!player || !player->HasAura(Id(BtSpells::SPELL_PARASITIC_SHADOWFIEND_PRIMARY)))
                continue;

            if (IsExemptFromIllidanInfectionRun(illidan, player))
                continue;

            if (FindTrapHunter(player, infection.position, infections, infection.hunterGuid))
                infection.isTrapAssigned = true;
        }
    }

    if (infections.empty())
        ResetIfSet(infectionsField);

    return false;
}

bool IllidanStormrageTrackInfectionsAction::FindTrapHunter(
    Player* infected, Position const& infectionPosition,
    std::unordered_map<ObjectGuid, IllidanInfection> const& infections, ObjectGuid& hunterGuid)
{
    for (auto const& [infectedGuid, infection] : infections)
    {
        if (IsIllidanTrapHunterReady(ObjectAccessor::GetPlayer(*bot, infection.hunterGuid)))
        {
            hunterGuid = infection.hunterGuid;
            return true;
        }
    }

    // Hunters do not trap for their own infections. Springing the trap puts threat on the hunter so
    // the Shadowfiends can immediately re-infect it.
    auto const& trapHunters =
        context->GetValue<GuidVector>("illidan stormrage trap hunters")->RefGet();
    ObjectGuid candidate;
    for (ObjectGuid const& guid : trapHunters)
    {
        if (IsIllidanTrapHunterReady(ObjectAccessor::GetPlayer(*bot, guid)))
        {
            candidate = guid;
            break;
        }
    }

    if (candidate.IsEmpty())
        return false;

    Aura const* parasite = GetParasiticShadowfiendAura(infected);
    int32 const parasiteMs = parasite ? parasite->GetDuration() : 0;
    bool const isCovered =
        IsFrostTrapAt(bot, infectionPosition, parasiteMs + ILLIDAN_FROST_TRAP_SLOW_MS);
    hunterGuid = isCovered ? ObjectGuid::Empty : candidate;
    return true;
}

// Kill the East Flame first. A tank whose Flame is dead moves to a grate stack, unless the East
// Flame is killed but the West tank dies, in which case the East tank attempts to take over.
bool IllidanStormrageAssistTanksHandleFlamesAction::Execute(Event /*event*/)
{
    // Only RepositionToAvoidEyeBlast sets this again, so it lasts only while the tank is crossing.
    // A tank that was stopped partway has to check again whether it has time to cross.
    bool const wasCrossingBeam = std::exchange(_isCrossingBeam, false) && bot->isMoving();

    Unit* flame = GetAssignedFlameOfAzzinoth(bot);
    if (!flame)
    {
        // An unrecorded Flame hasn't spawned yet, so the tank waits by its glaive.
        bool const isEast = IsEastFlameOfAzzinothTank(bot);
        BtInstanceState const* state = FindBtState(bot->GetInstanceId());
        bool const isRecorded =
            state && (isEast ? state->eastFlameGuid : state->westFlameGuid).has_value();
        Position position;
        if (isEast && isRecorded)
            position = ILLIDAN_E_GRATE_POSITION;
        else if (isEast)
            position = ILLIDAN_E_GLAIVE_WAITING_POSITION;
        else if (isRecorded)
            position = ILLIDAN_W_GRATE_POSITION;
        else
            position = ILLIDAN_W_GLAIVE_WAITING_POSITION;

        constexpr float waitTolerance = 0.5f;
        if (bot->GetExactDist2d(position) <= waitTolerance)
            return false;

        // A very rare case is that a Flame dies while an Eye Blast beam is incoming, in which case
        // the Flame tank is held from running in front of it on its way back to the grate.
        if (isRecorded)
        {
            EyeBlastDangerArea const dangerArea = GetEyeBlastDangerArea(bot);
            if (dangerArea.clearance > 0.0f && bot->GetExactDist2d(dangerArea.start) <=
                    ILLIDAN_EYE_BLAST_GRATE_RETURN_REACT_DISTANCE)
            {
                if (IsPositionInEyeBlastDangerArea(bot->GetPosition(), dangerArea))
                    return RepositionToAvoidEyeBlast(dangerArea, wasCrossingBeam);

                if (IsPathInEyeBlastDangerArea(bot->GetPosition(), position, dangerArea))
                    return false;
            }
        }

        return MoveTo(
            MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(),
            position.GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_COMBAT,
            true, false);
    }

    if (AI_VALUE(Unit*, "current target") != flame)
        return Attack(flame);

    if (flame->GetVictim() != bot)
        return false;

    EyeBlastDangerArea const dangerArea = GetEyeBlastDangerArea(bot);
    bool const isHeadNear = dangerArea.clearance > 0.0f &&
        bot->GetExactDist2d(dangerArea.start) <= ILLIDAN_EYE_BLAST_REACT_DISTANCE;
    if (isHeadNear && IsPositionInEyeBlastDangerArea(bot->GetPosition(), dangerArea))
        return RepositionToAvoidEyeBlast(dangerArea, wasCrossingBeam);

    return RepositionToAvoidBlaze(flame, isHeadNear ? &dangerArea : nullptr);
}

// Step out perpendicularly from the beam's path on the near side. If that would take the tank too
// close to a grate stack, cross to the far side instead, provided that the far side is clear of
// stacks and there is enough time to get across. A tank that is already crossing does not check the
// time again, because the beam getting closer would turn it back toward the stack. If both sides
// fail their conditions, move to the near side regardless. Risking fire on a grate stack is the
// lesser of two evils since the beam will one-shot the tank.
bool IllidanStormrageAssistTanksHandleFlamesAction::RepositionToAvoidEyeBlast(
    EyeBlastDangerArea const& dangerArea, bool wasCrossingBeam)
{
    float const dx = dangerArea.end.GetPositionX() - dangerArea.start.GetPositionX();
    float const dy = dangerArea.end.GetPositionY() - dangerArea.start.GetPositionY();
    float const length = dangerArea.start.GetExactDist2d(dangerArea.end);

    float const px = bot->GetPositionX();
    float const py = bot->GetPositionY();
    Position const closest =
        GetClosestPointOnSegment(dangerArea.start, dangerArea.end, bot->GetPosition());

    float const distToLine = bot->GetExactDist2d(closest);
    constexpr float sidestepMargin = 0.5f;
    float const moveDist = (dangerArea.clearance - distToLine) + sidestepMargin;

    float const rawDirX = px - closest.GetPositionX();
    float const rawDirY = py - closest.GetPositionY();
    float const rawDirLength = std::sqrt(rawDirX * rawDirX + rawDirY * rawDirY);
    float const dirX = rawDirLength == 0.0f ? -(dy / length) : rawDirX / rawDirLength;
    float const dirY = rawDirLength == 0.0f ? dx / length : rawDirY / rawDirLength;

    auto const isTooCloseToStack = [](Position const& position)
    {
        return std::ranges::any_of(ILLIDAN_GRATE_POSITIONS, [&position](Position const& stack)
        {
            return position.GetExactDist2d(stack) < ILLIDAN_EYE_BLAST_GRATE_STACK_DISTANCE;
        });
    };

    float const safeZ = bot->GetPositionZ();
    Position safePosition(px + dirX * moveDist, py + dirY * moveDist, safeZ);
    if (isTooCloseToStack(safePosition))
    {
        float const crossDist = distToLine + dangerArea.clearance + sidestepMargin;
        Position const otherSide(px - dirX * crossDist, py - dirY * crossDist, safeZ);
        bool const hasTimeToCross = closest.GetExactDist2d(dangerArea.start) >=
            ILLIDAN_EYE_BLAST_HAZARD_RADIUS + ILLIDAN_EYE_BLAST_CROSSING_DISTANCE;
        if (!isTooCloseToStack(otherSide) && (wasCrossingBeam || hasTimeToCross))
        {
            safePosition = otherSide;
            _isCrossingBeam = true;
        }
    }

    return MoveTo(
        MAP_BLACK_TEMPLE, safePosition.GetPositionX(), safePosition.GetPositionY(), safeZ, false,
        false, false, false, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool IllidanStormrageAssistTanksHandleFlamesAction::RepositionToAvoidBlaze(
    Unit* flame, EyeBlastDangerArea const* dangerArea)
{
    if (!bot->IsWithinMeleeRange(flame))
        return false;

    auto const [eastFlame, westFlame] = GetFlamesOfAzzinoth(bot);
    auto const& waypoints =
        flame == eastFlame ? ILLIDAN_E_GLAIVE_TANK_POSITIONS : ILLIDAN_W_GLAIVE_TANK_POSITIONS;

    constexpr float arrivalDist = 0.2f;
    if (bot->GetExactDist2d(waypoints[_tankStep]) <= arrivalDist && IsNearBlaze())
        _tankStep = (_tankStep + 1) % waypoints.size();

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, waypoints[_tankStep], arrivalDist, flame, moveX, moveY, backwards))
    {
        return false;
    }

    Position const stepPosition(moveX, moveY, bot->GetPositionZ());
    if (dangerArea && IsPathInEyeBlastDangerArea(bot->GetPosition(), stepPosition, *dangerArea))
        return false;

    return MoveTo(
        MAP_BLACK_TEMPLE, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool IllidanStormrageAssistTanksHandleFlamesAction::IsNearBlaze()
{
    return std::ranges::any_of(GetIllidanUnits(bot), [this](ObjectGuid const& guid)
    {
        if (guid.GetEntry() != Id(BtNpcs::NPC_BLAZE))
            return false;

        Unit* blaze = botAI->GetUnit(guid);
        return blaze && blaze->IsAlive() && bot->GetExactDist(blaze) <= ILLIDAN_BLAZE_CLEARANCE;
    });
}

// Illidan's numerous phases and threat drops make it a very sensitive fight with respect to initial
// tank aggro. Pets easily ruin pickups so their stances need to be managed.
bool IllidanStormrageSetPetStanceAction::Execute(Event /*event*/)
{
    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    return SetMinionStancesForHold(
        bot, ShouldIllidanPetsBePassive(bot, illidan), _previousReactStates);
}

bool IllidanStormrageSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}

bool IllidanStormrageCommandPetAttackAddAction::Execute(Event /*event*/)
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet)
        return false;

    bool const isNearNewShadowfiend = IsNearNewParasiticShadowfiend(botAI);
    Unit* victim = pet->GetVictim();
    if (isNearNewShadowfiend && victim &&
        victim->GetEntry() == Id(BtNpcs::NPC_PARASITIC_SHADOWFIEND))
    {
        CallBackPets(bot);
        return true;
    }

    IllidanPhase const phase =
        GetIllidanPhase(GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE));
    Unit* target =
        phase == IllidanPhase::Demon ? GetShadowDemonForPetToAttack(botAI, pet) : nullptr;
    if (!target && !isNearNewShadowfiend)
        target = GetNearestParasiticShadowfiend(botAI, pet);

    if (!target || !pet->IsValidAttackTarget(target))
        return false;

    return CommandPetAttack(pet, target);
}

bool IllidanStormragePositionAboveGrateAction::Execute(Event /*event*/)
{
    int32 const index = GetIllidanGrateStackIndex(bot);
    if (index < 0)
        return false;

    constexpr float stackTolerance = 0.2f;
    Position const& position = ILLIDAN_GRATE_POSITIONS[static_cast<size_t>(index)];
    if (bot->GetExactDist2d(position) <= stackTolerance)
        return false;

    // A bot that is channeling at takeoff finishes the channel. The Flames of Azzinoth do not spawn
    // until about 15s after takeoff, and ranged are within 8 yd of their grate stacks, leaving
    // plenty of time to finish any channel (and it is a prime time to use Evocation).
    return MoveTo(
        MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_FORCED, true, false);
}

bool IllidanStormrageClearDebuffWithImmunityAction::Execute(Event /*event*/)
{
    uint32 const spellId = GetSelfImmunitySpell(bot);
    return spellId && botAI->CanCastSpell(spellId, bot) && botAI->CastSpell(spellId, bot);
}

bool IllidanStormrageCancelImmunityAction::Execute(Event /*event*/)
{
    uint32 const spellId = GetSelfImmunitySpell(bot);
    if (!spellId || !bot->HasAura(spellId))
        return false;

    bot->RemoveOwnedAura(spellId, ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);
    return true;
}

// No actions can be taken when Shadow Prison is up, so during the Maiev arrival scene, shamans must
// recall in the 2.83s gap between Shadow Prison lifting and Illidan starting his attack.
bool IllidanStormrageRecallTotemsAction::Execute(Event /*event*/)
{
    uint32 const totemicRecall = Id(BtSpells::SPELL_TOTEMIC_RECALL);
    return botAI->CanCastSpell(totemicRecall, bot) && botAI->CastSpell(totemicRecall, bot);
}

bool IllidanStormragePositionForLandingAction::Execute(Event /*event*/)
{
    Position const& position = ILLIDAN_LANDING_STACK_POSITION;
    if (bot->GetExactDist2d(position) <= ILLIDAN_POSITION_TOLERANCE)
        return false;

    return MoveTo(
        MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool IllidanStormrageStopAttackingAction::Execute(Event /*event*/)
{
    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    bool isStopped = false;
    if (IsIllidanPickupChannelHeld(bot, illidan, bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL)))
    {
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        isStopped = true;
    }

    return StopAttackingTarget(bot, illidan) || isStopped;
}

bool IllidanStormrageSpreadRangedAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    Position position;
    if (phase == IllidanPhase::Demon)
    {
        if (!FindDemonFormSlot(illidan, position))
            return false;
    }
    else if (phase == IllidanPhase::Initial)
    {
        position = ILLIDAN_GRATE_CENTER;
    }
    else
    {
        int32 const slot = GetIllidanGrateIndex(bot, illidan);
        if (slot < 0)
            return false;

        position = GetGrateSlot(static_cast<size_t>(slot));

        if (!PlayerbotAI::IsHeal(bot))
        {
            // The tolerance comes off the range so that a bot that stops that far short of the
            // position is still in range.
            float const reach = GetStandardSpellRange(botAI) - ILLIDAN_POSITION_TOLERANCE +
                bot->GetCombatReach() + illidan->GetCombatReach();
            float const distance = illidan->GetExactDist2d(position);
            if (distance > reach)
            {
                float const scale = reach / distance;
                float const x = illidan->GetPositionX() +
                    (position.GetPositionX() - illidan->GetPositionX()) * scale;
                float const y = illidan->GetPositionY() +
                    (position.GetPositionY() - illidan->GetPositionY()) * scale;

                position.Relocate(x, y, position.GetPositionZ());
            }
        }
    }

    if (bot->GetExactDist2d(position) <= ILLIDAN_POSITION_TOLERANCE)
        return false;

    return MoveTo(
        MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        false, false, false, false, priority, true, false);
}

bool IllidanStormrageSpreadRangedAction::FindDemonFormSlot(Unit* illidan, Position& position)
{
    DemonFormLayout const layout = GetDemonFormLayout(*illidan);
    if (PlayerbotAI::IsHeal(bot))
    {
        int32 const slot = GetIllidanHealerIndex(bot, layout.healerSlots.size());
        if (slot < 0)
            return false;

        position = layout.healerSlots[static_cast<size_t>(slot)];
        return true;
    }

    constexpr bool inDemonForm = true;
    int32 const slot = GetIllidanRangedIndex(bot, layout.rangedDpsSlots.size(), inDemonForm);
    if (slot < 0)
        return false;

    position = layout.rangedDpsSlots[static_cast<size_t>(slot)];
    return true;
}

bool IllidanStormrageReachShadowDemonAction::Execute(Event /*event*/)
{
    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    Unit* demon = GetShadowDemonMovingToWarlockTank(botAI);
    if (!demon)
        return false;

    constexpr float reachMargin = 0.5f;

    float const range = GetStandardSpellRange(botAI);
    if (IsWithinStandardSpellRange(bot, demon, range))
        return false;

    float const reach = range + bot->GetCombatReach() + demon->GetCombatReach();
    float const distance = bot->GetExactDist2d(demon);

    float const step =
        std::min(PATH_STEP_DISTANCE, std::max(distance - reach, 0.0f) + reachMargin);
    float const x =
        bot->GetPositionX() + (demon->GetPositionX() - bot->GetPositionX()) / distance * step;
    float const y =
        bot->GetPositionY() + (demon->GetPositionY() - bot->GetPositionY()) / distance * step;

    Unit* victim = illidan->GetVictim();
    if (illidan->GetExactDist2d(x, y) < ILLIDAN_AURA_OF_DREAD_CLEARANCE ||
        (victim && victim->GetExactDist2d(x, y) < ILLIDAN_SHADOW_BLAST_CLEARANCE))
    {
        return false;
    }

    return MoveTo(
        MAP_BLACK_TEMPLE, x, y, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool IllidanStormrageMeleeStayAwayFromDemonFormAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    DemonFormLayout const layout = GetDemonFormLayout(*illidan);
    int32 const slot = GetIllidanMeleeIndex(bot, layout.meleeSlots.size());
    if (slot < 0)
        return false;

    Position const& position = layout.meleeSlots[static_cast<size_t>(slot)];
    if (bot->GetExactDist2d(position) <= ILLIDAN_POSITION_TOLERANCE)
    {
        FaceUnit(bot, illidan);
        return false;
    }

    return MoveTo(
        MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
        false, false, false, false, priority, true, false);
}

bool IllidanStormrageWarlockTankHandleDemonFormAction::Execute(Event /*event*/)
{
    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    // Warrior bots don't cast Vigilance on the warlock tank during the fight, but the warlock tank
    // could still have it from before the pull.
    bot->RemoveOwnedAura(
        Id(BtSpells::SPELL_VIGILANCE), ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);

    uint32 const shadowWard = AI_VALUE2(uint32, "spell id", "shadow ward");
    if (botAI->CanCastSpell(shadowWard, bot) && botAI->CastSpell(shadowWard, bot))
        return true;

    if (CastIllidanLifeTapIfLow(botAI))
        return true;

    Position const position = GetDemonFormLayout(*illidan).warlockTankPosition;
    if (bot->GetExactDist2d(position) > ILLIDAN_POSITION_TOLERANCE)
    {
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        return MoveTo(
            MAP_BLACK_TEMPLE, position.GetPositionX(), position.GetPositionY(),
            position.GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_FORCED,
            true, false);
    }

    if (GetIllidanDpsHold(bot, illidan) != IllidanDpsHold::None)
        return false;

    uint32 const searingPain = AI_VALUE2(uint32, "spell id", "searing pain");
    return IsInSpellReach(bot, illidan, searingPain) &&
        botAI->CanCastSpell(searingPain, illidan) && botAI->CastSpell(searingPain, illidan);
}

bool IllidanStormrageSeedShadowDemonsAction::Execute(Event /*event*/)
{
    if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
    {
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
        return true;
    }

    if (CastIllidanLifeTapIfLow(botAI))
        return true;

    uint32 const seed = AI_VALUE2(uint32, "spell id", "seed of corruption");
    Unit* target = FindSeedTarget(seed);
    return target && botAI->CanCastSpell(seed, target) && botAI->CastSpell(seed, target);
}

Unit* IllidanStormrageSeedShadowDemonsAction::FindSeedTarget(uint32 seed)
{
    SpellReach const reach = GetSpellReach(bot, seed);
    auto const canSeed = [this, seed, &reach](Unit* demon)
    {
        return demon && demon->IsAlive() && IsInSpellReach(bot, demon, reach) &&
            !demon->HasAura(seed, bot->GetGUID());
    };

    Unit* assignedDemon = GetShadowDemonForRangedToAttack(botAI, bot);
    if (canSeed(assignedDemon))
        return assignedDemon;

    for (ShadowDemon const& shadowDemon : GetShadowDemons(bot))
    {
        Unit* demon = botAI->GetUnit(shadowDemon.demonGuid);
        if (canSeed(demon))
            return demon;
    }

    return nullptr;
}

bool IllidanStormrageAssignTargetPriorityAction::Execute(Event /*event*/)
{
    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    IllidanPhase const phase = GetIllidanPhase(illidan);
    Unit* currentTarget = AI_VALUE(Unit*, "current target");

    Unit* target = nullptr;
    for (Unit* candidate : GetTargetsInPriorityOrder(illidan, phase))
    {
        if (candidate && candidate->IsAlive())
        {
            target = candidate;
            break;
        }
    }

    if (!target)
    {
        // Melee in Demon Form drop target if the only available targets are a Shadow Demon on the
        // warlock tank and/or Illidan so that `dps target` does not cause melee to attack them.
        if (phase != IllidanPhase::Demon || !PlayerbotAI::IsMelee(bot) ||
            (!currentTarget && !bot->GetVictim()))
        {
            return false;
        }

        StandDown(botAI);
        return true;
    }

    if (phase == IllidanPhase::Demon && PlayerbotAI::IsRangedDps(bot))
        StopChannelForShadowDemon(target);

    if (target == currentTarget)
        return false;

    bool const isHeld = target == illidan ?
        GetIllidanDpsHold(bot, illidan) != IllidanDpsHold::None :
        phase == IllidanPhase::Flying && IsFlameOfAzzinothDpsHeld(illidan);
    if (isHeld)
        return SelectTarget(botAI, target);

    return Attack(target);
}

std::vector<Unit*> IllidanStormrageAssignTargetPriorityAction::GetTargetsInPriorityOrder(
    Unit* illidan, IllidanPhase phase)
{
    if (phase == IllidanPhase::Demon)
    {
        if (IsIllidanWarlockTank(bot))
        {
            return { GetShadowDemonForRangedToAttack(botAI, bot), illidan };
        }
        else if (PlayerbotAI::IsMelee(bot))
        {
            return { GetShadowDemonForMeleeToAttack(botAI, bot), FindShadowfiendForMelee() };
        }
        else
        {
            return {
                GetShadowDemonForRangedToAttack(botAI, bot), FindShadowfiendForRanged(phase),
                illidan,
            };
        }
    }

    bool const isRanged = PlayerbotAI::IsRanged(bot);
    if (IsIllidanHumanoid(phase))
    {
        return {
            isRanged ? FindShadowfiendForRanged(phase) : FindShadowfiendForMelee(), illidan,
        };
    }

    if (phase != IllidanPhase::Flying)
        return {};

    auto const [eastFlame, westFlame] = GetFlamesOfAzzinoth(bot);
    if (isRanged)
        return { FindShadowfiendForRanged(phase), eastFlame, westFlame };

    // Melee stay at a grate stack in phase 2, so they attack a Flame only if it is in melee range.
    return {
        eastFlame && bot->IsWithinMeleeRange(eastFlame) ? eastFlame : nullptr,
        westFlame && bot->IsWithinMeleeRange(westFlame) ? westFlame : nullptr,
    };
}

// Melee attack a Shadowfiend only to finish one off (<50% HP) that is in melee range. Care is
// taken because picking up aggro on a Shadowfiend in melee range results in an immediate infection.
Unit* IllidanStormrageAssignTargetPriorityAction::FindShadowfiendForMelee()
{
    Unit* shadowfiend = GetNearestParasiticShadowfiend(botAI, bot);
    if (!shadowfiend || shadowfiend->GetHealthPct() >= ILLIDAN_SHADOWFIEND_FINISH_HEALTH_PCT)
        return nullptr;

    return bot->IsWithinMeleeRange(shadowfiend) ? shadowfiend : nullptr;
}

Unit* IllidanStormrageAssignTargetPriorityAction::FindShadowfiendForRanged(IllidanPhase phase)
{
    Unit* shadowfiend = GetNearestParasiticShadowfiend(botAI, bot);
    if (!shadowfiend)
        return nullptr;

    float const minDistance = phase == IllidanPhase::Flying ?
        ILLIDAN_SHADOWFIEND_RANGED_MIN_DISTANCE_PHASE_2 : ILLIDAN_SHADOWFIEND_RANGED_MIN_DISTANCE;
    return bot->GetDistance(shadowfiend) > minDistance &&
        IsWithinStandardSpellRange(botAI, shadowfiend) ? shadowfiend : nullptr;
}

// While a Shadow Demon is moving to the warlock tank, ranged DPS stop a channel on anything else,
// Evocation included, because a bot can neither move nor cast on the Demon until its channel ends.
void IllidanStormrageAssignTargetPriorityAction::StopChannelForShadowDemon(Unit* target)
{
    Spell* channel = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    if (!channel || channel->m_targets.GetUnitTargetGUID() == target->GetGUID())
        return;

    if (GetShadowDemonMovingToWarlockTank(botAI))
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
}

// Record the phase, the two Flames of Azzinoth, and when the tanks have aggro. The DPS, heal,
// totem, and pet holds all depend on these.
bool IllidanStormrageTrackPhasesAction::Execute(Event /*event*/)
{
    Unit* illidan = GetBtBoss(bot, BtBosses::DATA_ILLIDAN_STORMRAGE);
    if (!illidan)
        return false;

    uint32 const now = getMSTime();
    uint32 const instanceId = illidan->GetInstanceId();

    IllidanPhase const phase = GetIllidanPhase(illidan);
    bool updated = RecordIllidanPhase(instanceId, phase);
    BtInstanceState& state = BtState(instanceId);

    if (phase == IllidanPhase::Flying)
    {
        if (!state.eastFlameGuid || !state.westFlameGuid)
        {
            for (ObjectGuid const& guid : GetIllidanUnits(bot))
            {
                if (guid.GetEntry() != Id(BtNpcs::NPC_FLAME_OF_AZZINOTH))
                    continue;

                Creature* flame = botAI->GetCreature(guid);
                if (!flame || !flame->IsAlive())
                    continue;

                bool const isEast = flame->GetExactDist2d(ILLIDAN_E_GLAIVE_WAITING_POSITION) <
                    flame->GetExactDist2d(ILLIDAN_W_GLAIVE_WAITING_POSITION);
                auto& flameGuid = isEast ? state.eastFlameGuid : state.westFlameGuid;
                if (EmplaceIfUnset(flameGuid, flame->GetGUID()))
                {
                    EmplaceIfUnset(state.illidanFlamePhaseStartMs, now);
                    updated = true;
                }
            }
        }
    }
    else
    {
        updated |= ResetIfSet(state.eastFlameGuid);
        updated |= ResetIfSet(state.westFlameGuid);
    }

    if (!state.illidanTankAggroPhase && DoIllidanTanksHaveAggro(bot, illidan, phase))
    {
        state.illidanTankAggroPhase = phase;
        updated = true;
    }

    return updated;
}

bool IllidanStormrageClearHazardsAction::Execute(Event /*event*/)
{
    std::vector<uint32> const entries = {
        Id(BtNpcs::NPC_FLAME_CRASH),
        Id(BtNpcs::NPC_DEMON_FIRE),
        Id(BtNpcs::NPC_BLAZE),
    };
    bool isCleared = false;
    for (ObjectGuid const& guid :
         FindCreatureGuidsAround(bot, ILLIDAN_GRATE_CENTER, ILLIDAN_ADD_SEARCH_RADIUS, entries))
    {
        Creature* creature = botAI->GetCreature(guid);
        if (creature && creature->IsAlive())
        {
            creature->Kill(bot, creature);
            isCleared = true;
        }
    }

    return isCleared;
}

bool IllidanStormrageAnnounceClassRolesAction::Execute(Event /*event*/)
{
    return UpdateIllidanClassRoleAnnouncement(botAI);
}

bool IllidanStormrageAnnounceClassRolesAction::isUseful()
{
    return IsMechanicTrackerBot(bot, MAP_BLACK_TEMPLE);
}
