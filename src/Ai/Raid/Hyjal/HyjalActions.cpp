/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HyjalActions.h"
#include "EncounterHelpers.h"
#include "HyjalHelpers.h"
#include "Playerbots.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using namespace HyjalHelpers;
using namespace EncounterHelpers;

// Shared

bool HyjalResetEncounterStatesAction::Execute(Event /*event*/)
{
    bool reset = false;

    Action* winterchillAction = context->GetAction("rage winterchill spread ranged in circle");
    if (winterchillAction && static_cast<RageWinterchillSpreadRangedInCircleAction*>(
            winterchillAction)->ResetWinterchillPositionReached())
    {
        reset = true;
    }

    Action* anetheronAction = context->GetAction("anetheron spread ranged in circle");
    if (anetheronAction && static_cast<AnetheronSpreadRangedInCircleAction*>(
            anetheronAction)->ResetAnetheronPositionReached())
    {
        reset = true;
    }

    Action* kazrogalAction = context->GetAction("kaz'rogal move away from group");
    if (kazrogalAction && static_cast<KazrogalMoveAwayFromGroupAction*>(
            kazrogalAction)->ResetBelowManaThreshold())
    {
        reset = true;
    }

    if (!IsMechanicTrackerBot(bot, HYJAL_MAP_ID))
        return reset;

    reset |= HyjalResetInstance(bot->GetInstanceId());

    return reset;
}

bool HyjalRecordBossPullAction::Execute(Event /*event*/)
{
    return EmplaceIfUnset(HyjalState(bot->GetInstanceId()).bossPullMs, getMSTime());
}

bool HyjalAssistTankSelectBossAction::Execute(Event /*event*/)
{
    std::optional<uint32> const bossId = GetBossInProgress(bot, HYJAL_MAP_ID);
    return bossId && SelectTarget(botAI, GetHyjalBoss(bot, static_cast<HyjalBosses>(*bossId)));
}

bool HyjalAssistTankSelectBossAction::isUseful()
{
    return botAI->GetState() == BOT_STATE_NON_COMBAT;
}

bool HyjalMisdirectBossToMainTankAction::Execute(Event /*event*/)
{
    Unit* boss = GetHyjalBoss(bot, _boss);
    if (!boss)
        return false;

    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank || !mainTank->IsAlive())
        return false;

    return MisdirectToTank(botAI, boss, mainTank);
}

bool HyjalMainTankPositionBossAction::Execute(Event /*event*/)
{
    Unit* boss = GetHyjalBoss(bot, _boss);
    if (!boss)
        return false;

    if (AI_VALUE(Unit*, "current target") != boss)
        return Attack(boss);

    if (boss->GetVictim() != bot || !bot->IsWithinMeleeRange(boss))
        return false;

    if (bot->GetHealthPct() < _bailBelowHealthPct)
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(bot, _position, HYJAL_ARRIVAL_DISTANCE, boss, moveX, moveY, backwards))
        return false;

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool HyjalClearDebuffWithImmunityAction::Execute(Event /*event*/)
{
    uint32 const spellId = GetSelfImmunitySpell(bot);
    return spellId && botAI->CanCastSpell(spellId, bot) && botAI->CastSpell(spellId, bot);
}

// Rage Winterchill

// Healers and ranged DPS spread on their rings once, at the pull. After that, they move freely.
bool RageWinterchillSpreadRangedInCircleAction::Execute(Event /*event*/)
{
    if (_winterchillPositionReached)
        return false;

    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    float moveX;
    float moveY;
    float moveZ;
    if (!GetRangedRingStep(
            bot, WINTERCHILL_TANK_POSITION, WINTERCHILL_HEALER_RING_RADIUS,
            WINTERCHILL_RANGED_DPS_RING_RADIUS, _winterchillRingPoint, moveX, moveY, moveZ,
            _winterchillPositionReached))
    {
        return false;
    }

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, moveZ, false, false, false, false, priority, true, false);
}

// Melee look for an open position within Winterchill's melee range. If there isn't one, which is
// likely when Death and Decay lands on melee, they take the shortest way out of it and wait.
bool RageWinterchillMeleeManeuverThroughDeathAndDecayAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* winterchill = GetHyjalBoss(bot, HyjalBosses::DATA_RAGE_WINTERCHILL);
    if (!winterchill)
        return false;

    Position pool;
    if (!GetDeathAndDecayPosition(botAI, pool))
        return false;

    float moveX;
    float moveY;
    float moveZ;
    if (!GetMeleeHazardManeuverStep(
            bot, winterchill, { pool }, DEATH_AND_DECAY_HAZARD_RADIUS, {}, moveX, moveY, moveZ))
    {
        return false;
    }

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, moveZ, false, false, false, false, priority, true, false);
}

// Avoid aoe skips Death and Decay, because its 20 yd radius is over Playerbots.MaxAoeAvoidRadius
// (15 yd by default). Ranged instead move to a point 1.5 yd past its edge that keeps them in range
// of their target, the way avoid aoe leaves smaller pools, or fall back to FleePosition if there's
// no such point.
bool RageWinterchillRangedGetOutOfDeathAndDecayAction::Execute(Event /*event*/)
{
    Position pool;
    if (!GetDeathAndDecayPosition(botAI, pool))
        return false;

    constexpr uint32 minInterval = 0;
    return StepOutOfArea(pool, DEATH_AND_DECAY_HAZARD_RADIUS, {}, minInterval) ||
        FleePosition(pool, DEATH_AND_DECAY_HAZARD_RADIUS, minInterval);
}

// Anetheron

bool AnetheronMisdirectBossAndInfernalsToTanksAction::Execute(Event /*event*/)
{
    Unit* anetheron = GetHyjalBoss(bot, HyjalBosses::DATA_ANETHERON);
    if (!anetheron)
        return false;

    Player* tank = nullptr;
    Unit* enemy = nullptr;
    if (anetheron->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT)
    {
        tank = GetGroupMainTank(bot);
        enemy = anetheron;
    }
    else if (Unit* infernal = GetLooseInfernal(botAI))
    {
        tank = GetInfernalTank(bot);
        enemy = infernal;
    }

    if (!enemy || !tank || !tank->IsAlive())
        return false;

    return MisdirectToTank(botAI, enemy, tank);
}

// As with Winterchill, the circle is just an initial spread, but against Anetheron, bots keep
// spreading a little all fight with FleePosition because of Carrion Swarm.
bool AnetheronSpreadRangedInCircleAction::Execute(Event /*event*/)
{
    if (_anetheronPositionReached)
    {
        constexpr uint32 minInterval = 2 * IN_MILLISECONDS;
        if (Player* nearestPlayer = GetNearestPlayerInRadius(bot, ANETHERON_RANGED_SPREAD_DISTANCE))
        {
            return FleePosition(
                nearestPlayer->GetPosition(), ANETHERON_RANGED_SPREAD_DISTANCE, minInterval);
        }

        return false;
    }

    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    float moveX;
    float moveY;
    float moveZ;
    if (!GetRangedRingStep(
            bot, ANETHERON_TANK_POSITION, ANETHERON_HEALER_RING_RADIUS,
            ANETHERON_RANGED_DPS_RING_RADIUS, _anetheronRingPoint, moveX, moveY, moveZ,
            _anetheronPositionReached))
    {
        return false;
    }

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, moveZ, false, false, false, false, priority, true, false);
}

// Everyone standing near Inferno's target is about to be stunned, since the Infernal lands on the
// targeted player. The 3.5s cast is the whole window, and stepping out during the cast also gets
// bots out of the Infernal's Immolation radius before the damage begins.
bool AnetheronMoveAwayFromInfernoTargetAction::Execute(Event /*event*/)
{
    Unit* anetheron = GetHyjalBoss(bot, HyjalBosses::DATA_ANETHERON);
    if (!anetheron)
        return false;

    Player* infernoTarget = GetInfernoTarget(anetheron);
    if (!infernoTarget || infernoTarget == bot)
        return false;

    constexpr uint32 minInterval = 0;
    return FleePosition(infernoTarget->GetPosition(), INFERNAL_CLEARANCE, minInterval);
}

// The Inferno target, and anybody else an Infernal attacks, runs to the Infernal position nearer
// the Infernal tank, so that the Infernal lands there or follows them there.
bool AnetheronBringInfernalToInfernalTankAction::Execute(Event /*event*/)
{
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, GetInfernalTankPosition(bot), HYJAL_ARRIVAL_DISTANCE, nullptr, moveX, moveY,
            backwards))
    {
        return false;
    }

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);
}

// An Infernal burns everybody within 10 yd with Immolation, so everybody but the tanks and the
// Infernal's target moves out of it.
bool AnetheronGetOutOfImmolationAction::Execute(Event /*event*/)
{
    Unit* infernal = GetNearestInfernal(botAI);
    if (!infernal)
        return false;

    constexpr uint32 minInterval = 0;
    return FleePosition(infernal->GetPosition(), INFERNAL_CLEARANCE, minInterval);
}

// Note that Infernals cannot be taunted.
bool AnetheronInfernalTankTakePositionAction::Execute(Event /*event*/)
{
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, GetInfernalTankPosition(bot), HYJAL_ARRIVAL_DISTANCE,
            GetInfernalTargetingBot(botAI), moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

// Melee stay on Anetheron throughout. Ranged attack Infernals if they are reasonably nearby.
bool AnetheronAssignDpsPriorityAction::Execute(Event /*event*/)
{
    Unit* anetheron = GetHyjalBoss(bot, HyjalBosses::DATA_ANETHERON);
    if (!anetheron)
        return false;

    if (PlayerbotAI::IsMelee(bot))
        return AI_VALUE(Unit*, "current target") != anetheron && Attack(anetheron);

    if (Unit* infernal = GetInfernalToAttack(botAI, anetheron))
    {
        // Wait for the tank to pick up the Infernal before attacking it.
        Player* infernalTank = GetInfernalTank(bot);
        if (!infernalTank || infernal->GetVictim() == infernalTank)
            return AI_VALUE(Unit*, "current target") != infernal && Attack(infernal);
    }

    return AI_VALUE(Unit*, "current target") != anetheron && Attack(anetheron);
}

// Kaz'rogal

bool KazrogalAssistTanksMoveInFrontAction::Execute(Event /*event*/)
{
    Player* mainTank = GetGroupMainTank(bot);
    if (!mainTank)
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, mainTank->GetPosition(), KAZROGAL_ASSIST_TANK_ARRIVAL_DISTANCE, nullptr, moveX,
            moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool KazrogalSpreadRangedInArcAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* kazrogal = GetHyjalBoss(bot, HyjalBosses::DATA_KAZROGAL);
    if (!kazrogal)
        return false;

    float targetX;
    float targetY;
    if (!GetKazrogalRangedArcSlot(bot, kazrogal, targetX, targetY) ||
        bot->GetExactDist2d(targetX, targetY) <= HYJAL_ARRIVAL_DISTANCE)
    {
        return false;
    }

    constexpr float moveDist = 3.5f;
    float moveX;
    float moveY;
    float moveZ;
    if (!CanTakeStepTowards(bot, targetX, targetY, moveDist, moveX, moveY, moveZ))
        return false;

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, moveZ, false, false, false, false, priority, true, false);
}

// A healer reaching for a heal target stays where the reach leaves it.
bool KazrogalSpreadRangedInArcAction::isUseful()
{
    return !PlayerbotAI::IsHeal(bot) ||
        AI_VALUE(ObjectGuid, "kaz'rogal healer reach target").IsEmpty();
}

// Once a bot drops to MARK_DANGER_MANA, it stays away from the group until it's back above
// MARK_REJOIN_MANA, so it doesn't run back and forth while its mana hovers near one level.
bool KazrogalMoveAwayFromGroupAction::Execute(Event /*event*/)
{
    if (bot->GetPower(POWER_MANA) > MARK_REJOIN_MANA)
    {
        _belowManaThreshold = false;
        return false;
    }

    _belowManaThreshold = true;

    Player* nearestPlayer = GetNearestPlayerInRadius(bot, MARK_EXPLOSION_CLEARANCE);
    if (!nearestPlayer)
        return false;

    float const step = MARK_EXPLOSION_CLEARANCE - bot->GetExactDist2d(nearestPlayer);

    // A bot nearer to Kaz'rogal than the nearest player moves straight away from him, and any
    // other bot moves away from that player, so bots get clear of him before spreading sideways.
    Unit* kazrogal = GetHyjalBoss(bot, HyjalBosses::DATA_KAZROGAL);
    if (kazrogal && nearestPlayer->GetExactDist2d(kazrogal) > bot->GetExactDist2d(kazrogal))
        return MoveAway(kazrogal, step);

    return MoveAway(nearestPlayer, step);
}

// The bot is staying away from the group until its mana recovers.
bool KazrogalMoveAwayFromGroupAction::IsBelowManaThreshold(AiObjectContext* botContext)
{
    Action* action = botContext->GetAction("kaz'rogal move away from group");
    return action && static_cast<KazrogalMoveAwayFromGroupAction*>(action)->_belowManaThreshold;
}

bool KazrogalActivateAspectOfTheViperAction::Execute(Event /*event*/)
{
    return botAI->CanCastSpell(Id(HyjalSpells::SPELL_ASPECT_OF_THE_VIPER), bot) &&
        botAI->CastSpell(Id(HyjalSpells::SPELL_ASPECT_OF_THE_VIPER), bot);
}

bool KazrogalCancelImmunityAction::Execute(Event /*event*/)
{
    uint32 const spellId = GetSelfImmunitySpell(bot);
    if (!spellId || !bot->HasAura(spellId))
        return false;

    bot->RemoveOwnedAura(spellId, ObjectGuid::Empty, 0, AURA_REMOVE_BY_CANCEL);
    return true;
}

// Life Tap first, then cast Shadow Ward if there isn't enough health to do so.
bool KazrogalWarlockManageManaAction::Execute(Event /*event*/)
{
    if (bot->GetPower(POWER_MANA) <= MARK_LIFE_TAP_MANA &&
        botAI->CanCastSpell("life tap", bot) && botAI->CastSpell("life tap", bot))
    {
        return true;
    }

    if (!HasMarkOfKazrogal(bot))
        return false;

    return botAI->CanCastSpell("shadow ward", bot) && botAI->CastSpell("shadow ward", bot);
}

// Azgalor

// Ranged stay out of Cleave and a Lesser Doomguard's War Stomp, and spread from each other unless
// they're attacking the Doomguard.
bool AzgalorSpreadRangedAction::Execute(Event /*event*/)
{
    Unit* azgalor = GetHyjalBoss(bot, HyjalBosses::DATA_AZGALOR);
    if (!azgalor)
        return false;

    constexpr uint32 minInterval = 0;
    Unit* victim = azgalor->GetVictim();
    if (victim && !IsSafeFromAzgalorCleave(
            azgalor, bot->GetPositionX(), bot->GetPositionY(), CLEAVE_CLEARANCE))
    {
        Position const tank = victim->GetPosition();
        if (StepOutOfArea(tank, CLEAVE_CLEARANCE, {}, minInterval) ||
            FleePosition(tank, CLEAVE_CLEARANCE, minInterval))
        {
            return true;
        }
    }

    Unit* doomguard = GetLesserDoomguard(botAI);
    if (doomguard && bot->GetExactDist2d(doomguard) < DOOMGUARD_WAR_STOMP_HAZARD_RADIUS)
    {
        return FleePosition(
            doomguard->GetPosition(), DOOMGUARD_WAR_STOMP_HAZARD_RADIUS, minInterval);
    }

    if (doomguard && AI_VALUE(Unit*, "current target") == doomguard)
        return false;

    Player* nearestPlayer = GetNearestPlayerInRadius(bot, AZGALOR_RANGED_SPREAD_DISTANCE);
    return nearestPlayer &&
        FleePosition(nearestPlayer->GetPosition(), AZGALOR_RANGED_SPREAD_DISTANCE);
}

// As with Winterchill, melee look for an open position within Azgalor's melee range, but never in
// his front, because of Cleave. If there isn't one, they take the shortest way out of Rain of Fire
// that stays out of Cleave.
bool AzgalorMeleeManeuverThroughFireAction::Execute(Event /*event*/)
{
    constexpr MovementPriority priority = MovementPriority::MOVEMENT_COMBAT;
    if (IsWaitingForLastMove(priority))
        return false;

    Unit* azgalor = GetHyjalBoss(bot, HyjalBosses::DATA_AZGALOR);
    if (!azgalor)
        return false;

    std::vector<Position> const& pools = GetRainOfFirePositions(botAI);
    if (pools.empty())
        return false;

    std::vector<BlockedArc> const cleaveArc = {
        { azgalor->GetOrientation(), CLEAVE_ARC_CLEARANCE / 2.0f } };

    auto cleaveSafe = [azgalor](float x, float y)
    {
        return IsSafeFromAzgalorCleave(azgalor, x, y, CLEAVE_HAZARD_RADIUS);
    };

    float moveX;
    float moveY;
    float moveZ;
    if (!GetMeleeHazardManeuverStep(
            bot, azgalor, pools, RAIN_OF_FIRE_HAZARD_RADIUS, cleaveArc, moveX, moveY, moveZ,
            cleaveSafe))
    {
        return false;
    }

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, moveZ, false, false, false, false, priority, true, false);
}

// Avoid aoe is held for the whole Azgalor fight. Ranged instead move to a point 1.5 yd past Rain of
// Fire's edge that keeps them in range of their target, or fall back to FleePosition if there's no
// such point.
bool AzgalorRangedGetOutOfRainOfFireAction::Execute(Event /*event*/)
{
    std::vector<Position> const& pools = GetRainOfFirePositions(botAI);
    if (pools.empty())
        return false;

    Position const& pool = pools.front();
    constexpr uint32 minInterval = 0;
    return StepOutOfArea(pool, RAIN_OF_FIRE_HAZARD_RADIUS, {}, minInterval) ||
        FleePosition(pool, RAIN_OF_FIRE_HAZARD_RADIUS, minInterval);
}

bool AzgalorMoveToDoomguardTankAction::Execute(Event /*event*/)
{
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, AZGALOR_DOOMGUARD_POSITION, HYJAL_ARRIVAL_DISTANCE, nullptr, moveX, moveY,
            backwards))
    {
        return false;
    }

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);
}

bool AzgalorTankPositionDoomguardAction::Execute(Event /*event*/)
{
    Position const& position = AZGALOR_DOOMGUARD_POSITION;

    Unit* doomguard = GetLesserDoomguard(botAI);
    if (doomguard)
    {
        if (AI_VALUE(Unit*, "current target") != doomguard)
            return Attack(doomguard);

        if (doomguard->GetVictim() != bot || !bot->IsWithinMeleeRange(doomguard))
            return false;
    }
    else if (bot->GetExactDist2d(position) <= HYJAL_ARRIVAL_DISTANCE)
    {
        // If at position and still no Doomguard, just wait.
        return true;
    }

    // With no Doomguard up, this moves to the tanking position preemptively.
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, position, HYJAL_ARRIVAL_DISTANCE, doomguard, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool AzgalorAssignDpsPriorityAction::Execute(Event /*event*/)
{
    Unit* azgalor = GetHyjalBoss(bot, HyjalBosses::DATA_AZGALOR);
    if (!azgalor)
        return false;

    if (PlayerbotAI::IsMelee(bot))
        return AI_VALUE(Unit*, "current target") != azgalor && Attack(azgalor);

    Unit* target = GetAzgalorRangedTarget(botAI, azgalor);
    return AI_VALUE(Unit*, "current target") != target && Attack(target);
}

bool AzgalorCommandPetTargetAction::Execute(Event /*event*/)
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet)
        return false;

    Unit* target = GetAzgalorPetTarget(botAI, pet);
    return target && CommandPetAttack(pet, target);
}

// Archimonde

bool ArchimondeSetTremorTotemAction::Execute(Event /*event*/)
{
    constexpr uint32 tremorTotem = Id(HyjalSpells::SPELL_TREMOR_TOTEM);
    return botAI->CanCastSpell(tremorTotem, bot) && botAI->CastSpell(tremorTotem, bot);
}

bool ArchimondeSetTremorTotemAction::isUseful()
{
    return !AI_VALUE2(bool, "has totem", "tremor totem");
}

// Air Burst (32014) knocks back everybody within 13 yd of its target. Losing the whole melee group
// at once is what has to be avoided, since Archimonde starts wagging his fat finger and
// one-shotting ranged with Finger of Death (31984) when nobody is left in melee range. So the
// target moves away from the tank, or if the tank is the target, the bots near it move away.
bool ArchimondeKeepAirBurstAwayFromTankAction::Execute(Event /*event*/)
{
    Unit* archimonde = GetHyjalBoss(bot, HyjalBosses::DATA_ARCHIMONDE);
    if (!ShouldMoveFromAirBurst(bot, archimonde, GetAirBurstTarget(archimonde)))
        return false;

    Unit* tank = archimonde->GetVictim();
    return MoveAway(tank, AIR_BURST_CLEARANCE - bot->GetExactDist2d(tank));
}

bool ArchimondeSpreadRangedAction::Execute(Event /*event*/)
{
    Player* nearestPlayer = GetNearestPlayerInRadius(bot, ARCHIMONDE_RANGED_SPREAD_DISTANCE);
    if (!nearestPlayer)
        return false;

    constexpr uint32 minInterval = 3 * IN_MILLISECONDS;
    return FleePosition(
        nearestPlayer->GetPosition(), ARCHIMONDE_RANGED_SPREAD_DISTANCE, minInterval);
}

// Bots near Doomfire move away from the trail around them, steered more strongly where it's closer,
// until they're DOOMFIRE_CLEARANCE from it. Where the trail on opposite sides of a bot pulls
// equally, or that way is blocked, the bot tries 12 directions instead. Once clear, a bot out of
// range of Archimonde moves back toward him a step at a time, never near the trail.
bool ArchimondeAvoidDoomfireAction::Execute(Event /*event*/)
{
    Unit* archimonde = GetHyjalBoss(bot, HyjalBosses::DATA_ARCHIMONDE);
    if (!archimonde)
        return false;

    MovementPriority const escapePriority = PlayerbotAI::IsHeal(bot) ?
        MovementPriority::MOVEMENT_COMBAT : MovementPriority::MOVEMENT_FORCED;
    // Never below the approach's priority, so this can't refuse a move the approach could make.
    if (IsWaitingForLastMove(escapePriority))
        return false;

    std::vector<Position> const& trail = GetDoomfirePositions(botAI);

    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();

    Position const* nearest = nullptr;
    float nearestDistance = std::numeric_limits<float>::max();
    float totalDx = 0.0f;
    float totalDy = 0.0f;

    for (Position const& part : trail)
    {
        float const d = bot->GetExactDist2d(part);
        if (d >= DOOMFIRE_FIELD_RADIUS)
            continue;

        if (d < nearestDistance)
        {
            nearest = &part;
            nearestDistance = d;
        }

        if (d > 0.0f)
        {
            float const weight = (DOOMFIRE_FIELD_RADIUS - d) / DOOMFIRE_FIELD_RADIUS;
            totalDx += (botX - part.GetPositionX()) / d * weight;
            totalDy += (botY - part.GetPositionY()) / d * weight;
        }
    }

    // CanTakeStepTowards refuses moves under 0.5 yd.
    constexpr float minEscapeDistance = 0.5f;
    if (nearest && nearestDistance <= DOOMFIRE_CLEARANCE - minEscapeDistance)
    {
        float const escapeDistance = DOOMFIRE_CLEARANCE - nearestDistance;
        float const fieldStrength = std::sqrt(totalDx * totalDx + totalDy * totalDy);
        constexpr float minFieldStrength = 0.05f;

        float stepX;
        float stepY;
        float stepZ;
        bool const found =
            (fieldStrength >= minFieldStrength &&
             CanTakeStepTowards(
                 bot, botX + totalDx / fieldStrength * escapeDistance,
                 botY + totalDy / fieldStrength * escapeDistance, escapeDistance, stepX, stepY,
                 stepZ)) ||
            GetFanEscapeStep(trail, stepX, stepY, stepZ);

        if (found)
        {
            bool const backwards = archimonde->GetVictim() == bot;
            return MoveTo(
                HYJAL_MAP_ID, stepX, stepY, stepZ, false, false, false, false, escapePriority,
                true, backwards);
        }

        // If terrain blocks every direction, a bot in the trail falls back to the standard flee.
        if (nearestDistance < DOOMFIRE_HAZARD_RADIUS)
            return FleePosition(*nearest, DOOMFIRE_HAZARD_RADIUS, 0);

        return false;
    }

    bool const inPosition = PlayerbotAI::IsRanged(bot) ?
        IsWithinStandardSpellRange(botAI, archimonde) :
        bot->GetExactDist2d(archimonde) <= bot->GetMeleeRange(archimonde) - MELEE_RANGE_INSET;

    if (inPosition)
        return false;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, archimonde->GetPosition(), HYJAL_ARRIVAL_DISTANCE, nullptr, moveX, moveY,
            backwards))
    {
        return false;
    }

    if (IsPositionNearDoomfire(botAI, moveX, moveY, DOOMFIRE_CLEARANCE))
        return false;

    return MoveTo(
        HYJAL_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

// Of 12 reachable points DOOMFIRE_CLEARANCE around the bot, the one farthest from the trail.
bool ArchimondeAvoidDoomfireAction::GetFanEscapeStep(
    std::vector<Position> const& trail, float& stepX, float& stepY, float& stepZ)
{
    constexpr uint8 fanSteps = 12;
    float bestClearance = -1.0f;
    bool found = false;

    for (uint8 i = 0; i < fanSteps; ++i)
    {
        float const angle = 2.0f * static_cast<float>(M_PI) * i / fanSteps;
        float const testX = bot->GetPositionX() + std::cos(angle) * DOOMFIRE_CLEARANCE;
        float const testY = bot->GetPositionY() + std::sin(angle) * DOOMFIRE_CLEARANCE;

        float clearance = DOOMFIRE_FIELD_RADIUS;
        for (Position const& part : trail)
            clearance = std::min(clearance, part.GetExactDist2d(testX, testY));

        float testStepX;
        float testStepY;
        float testStepZ;
        if (clearance <= bestClearance ||
            !CanTakeStepTowards(
                bot, testX, testY, DOOMFIRE_CLEARANCE, testStepX, testStepY, testStepZ))
        {
            continue;
        }

        bestClearance = clearance;
        stepX = testStepX;
        stepY = testStepY;
        stepZ = testStepZ;
        found = true;
    }

    return found;
}
