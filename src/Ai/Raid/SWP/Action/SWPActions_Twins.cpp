/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SWPActions.h"
#include "EncounterHelpers.h"
#include "Pet.h"
#include "Playerbots.h"
#include "SWPEncounter_Twins.h"
#include "SWPShared.h"
#include "ThreatHelpers.h"

using namespace SwpHelpers;
using namespace EncounterHelpers;

bool EredarTwinsAnnounceClassRolesAction::Execute(Event /*event*/)
{
    return UpdateEredarTwinsClassRoleAnnouncement(botAI);
}

bool EredarTwinsAnnounceClassRolesAction::isUseful()
{
    return IsMechanicTrackerBot(bot, SWP_MAP_ID);
}

bool EredarTwinsJumpFromBalconyAction::Execute(Event /*event*/)
{
    Position const& jumpPosition = EREDAR_TWINS_P1_RANGED_POSITION;
    if (bot->GetExactDist2d(jumpPosition) > SWP_ARRIVAL_DISTANCE)
    {
        float moveX;
        float moveY;
        bool backwards;
        if (!GetStepToPosition(
                bot, jumpPosition, SWP_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
        {
            return false;
        }

        return MoveTo(
            SWP_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
            MovementPriority::MOVEMENT_FORCED, true, false);
    }

    // While Sacrolash lives, bots land on her side, clear of the Alythess tank's path and Blazes.
    Position const& landingPosition = FindSacrolash(bot) && !IsAlythessTank(bot) ?
        EREDAR_TWINS_SACROLASH_LANDING_POSITION : EREDAR_TWINS_ALYTHESS_LANDING_POSITION;

    return JumpTo(
        SWP_MAP_ID, landingPosition.GetPositionX(), landingPosition.GetPositionY(),
        landingPosition.GetPositionZ(), MovementPriority::MOVEMENT_FORCED);
}

bool EredarTwinsMisdirectToTanksAction::Execute(Event /*event*/)
{
    Unit* sacrolash = FindSacrolash(bot);
    if (!sacrolash)
        return false;

    Unit* boss = sacrolash;
    Player* tank = nullptr;
    if (sacrolash->GetHealthPct() <= BOSS_ENGAGED_HEALTH_PCT)
    {
        // After the pull, hunters misdirect Sacrolash to her second tank on threat, who must stay
        // ahead of DPS because Confounding Blow confuses her victim for 6s, resulting in her
        // turning to the next-highest threat target.
        tank = GetSacrolashSecondTank(bot, sacrolash);
    }
    else if (IsAlythessPullMisdirectHunter(bot))
    {
        boss = FindAlythess(bot);
        tank = GetAlythessTank(bot);
    }
    else
    {
        tank = GetSacrolashPullTank(bot);
    }

    if (!boss || !tank || !tank->IsAlive())
        return false;

    return MisdirectToTank(botAI, boss, tank);
}

bool EredarTwinsPositionSacrolashTanksAction::Execute(Event /*event*/)
{
    Unit* sacrolash = FindSacrolash(bot);
    if (!sacrolash)
        return false;

    if (AI_VALUE(Unit*, "current target") != sacrolash)
        return Attack(sacrolash);

    // Once one tank has aggro on Sacrolash, the other Sacrolash tanks go to the tank position and
    // wait for the tank with aggro to move her, instead of fighting for aggro out of position.
    Unit* victim = sacrolash->GetVictim();
    Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
    if (!victimPlayer || !IsSacrolashTank(victimPlayer) ||
        !victimPlayer->IsWithinMeleeRange(sacrolash))
    {
        return false;
    }

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, SACROLASH_TANK_POSITION, EREDAR_TWINS_ARRIVAL_DISTANCE, sacrolash, moveX, moveY,
            backwards))
    {
        return false;
    }

    return MoveTo(
        SWP_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool EredarTwinsAlythessTankMoveOutOfBlazeAction::Execute(Event /*event*/)
{
    Unit* alythess = FindAlythess(bot);
    if (!alythess)
        return false;

    if (AI_VALUE(Unit*, "current target") != alythess)
        return Attack(alythess);

    uint8 index = _alythessTankStep.value_or(ALYTHESS_TANK_FIRST_INDEX);
    if (!IsAlythessTankPositionSafe(botAI, GetAlythessTankPosition(alythess, index)))
    {
        uint8 next = index;
        do
        {
            next = static_cast<uint8>((next + 1) % ALYTHESS_TANK_POSITIONS.size());
        } while (next != index &&
                 !IsAlythessTankPositionSafe(botAI, GetAlythessTankPosition(alythess, next)));

        if (next == index)
            return false;

        index = next;
        _alythessTankStep = index;
    }

    // Alythess doesn't chase, so the tank takes its positions whether or not it has aggro.
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, GetAlythessTankPosition(alythess, index), ALYTHESS_TANK_ARRIVAL_DISTANCE,
            alythess, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        SWP_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool EredarTwinsRangedStackAtBalconyEdgeAction::Execute(Event /*event*/)
{
    // A bot that jumped down returns to the balcony in one move, which paths it up the ramp. Steps
    // are straight lines at the bot's own height, so stepping would take it under the balcony.
    Position const& position = EREDAR_TWINS_P1_RANGED_POSITION;
    if (bot->GetPositionZ() <= EREDAR_TWINS_BALCONY_Z)
    {
        return MoveTo(
            SWP_MAP_ID, position.GetPositionX(), position.GetPositionY(), position.GetPositionZ(),
            false, false, false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
    }

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, position, EREDAR_TWINS_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        SWP_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool EredarTwinsRangedStackAtBalconyEdgeAction::isUseful()
{
    return bot->GetPositionZ() <= EREDAR_TWINS_BALCONY_Z ||
        bot->GetExactDist2d(EREDAR_TWINS_P1_RANGED_POSITION) > EREDAR_TWINS_ARRIVAL_DISTANCE;
}

bool EredarTwinsStackBehindAlythessAction::Execute(Event /*event*/)
{
    Unit* alythess = FindAlythess(bot);
    if (!alythess)
        return false;

    Position const position = GetEredarTwinsPhase2RouteTarget(botAI, alythess);
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, position, EREDAR_TWINS_P2_STACK_ARRIVAL_DISTANCE, nullptr, moveX, moveY,
            backwards))
    {
        return false;
    }

    return MoveTo(
        SWP_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool EredarTwinsStepAsideFromStackAction::Execute(Event /*event*/)
{
    Unit* alythess = FindAlythess(bot);
    if (!alythess)
        return false;

    Position const position = GetEredarTwinsStepAsidePosition(
        alythess, bot->GetPositionZ() > EREDAR_TWINS_BALCONY_Z);
    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, position, EREDAR_TWINS_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        SWP_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);
}

bool EredarTwinsStartDpsHoldTimerAction::Execute(Event /*event*/)
{
    return EmplaceIfUnset(EredarTwinsState(bot->GetInstanceId()).dpsHoldStartMs, getMSTime());
}

bool EredarTwinsDpsPrioritizeSacrolashAction::Execute(Event /*event*/)
{
    Unit* sacrolash = FindSacrolash(bot);
    Unit* twinTarget = sacrolash ? sacrolash : FindAlythess(bot);

    if (!twinTarget)
        return false;

    EredarTwinsThreatHolds const holds =
        AI_VALUE(EredarTwinsThreatHolds, "eredar twins threat holds");
    bool const shouldHoldThreat =
        (sacrolash ? holds.sacrolash : holds.alythess) == twinTarget->GetGUID();

    if (shouldHoldThreat)
    {
        return IsAttackingTarget(bot, twinTarget) ? StopAttackingTarget(bot, twinTarget) :
            SelectTarget(botAI, twinTarget);
    }

    if (AI_VALUE(Unit*, "current target") == twinTarget)
        return false;

    return IsEredarTwinsStartHoldActive(bot) ? SelectTarget(botAI, twinTarget) :
        Attack(twinTarget);
}

bool EredarTwinsSetPetStanceAction::Execute(Event /*event*/)
{
    return SetMinionStancesForHold(
        bot, IsEredarTwinsStartHoldWindowActive(bot), _previousReactStates);
}

bool EredarTwinsSetPetStanceAction::ResetPetStance()
{
    bool const restored = SetMinionStancesForHold(bot, false, _previousReactStates);
    _previousReactStates.clear();
    return restored;
}

// Vanish ends the Conflagration cast immediately so a rogue that can Vanish does not need to run.
bool EredarTwinsVanishFromConflagrationAction::Execute(Event /*event*/)
{
    return botAI->CanCastSpell("vanish", bot) && botAI->CastSpell("vanish", bot);
}

bool EredarTwinsVanishFromConflagrationAction::isUseful()
{
    return bot->getClass() == CLASS_ROGUE;
}

bool EredarTwinsConflagrationTargetMoveFromGroupAction::Execute(Event /*event*/)
{
    Position const& position = bot->GetPositionZ() > EREDAR_TWINS_BALCONY_Z ?
        EREDAR_TWINS_BALCONY_CONFLAG_POSITION : EREDAR_TWINS_FLOOR_CONFLAG_POSITION;

    float moveX;
    float moveY;
    bool backwards;
    if (!GetStepToPosition(
            bot, position, EREDAR_TWINS_ARRIVAL_DISTANCE, nullptr, moveX, moveY, backwards))
    {
        return false;
    }

    return MoveTo(
        SWP_MAP_ID, moveX, moveY, bot->GetPositionZ(), false, false, false, false,
        MovementPriority::MOVEMENT_FORCED, true, false);
}

bool EredarTwinsDispelConflagrationTargetAction::Execute(Event /*event*/)
{
    Player* target = FindEredarTwinsStunnedConflagrationTarget(bot);
    if (!target)
        return false;

    // Rank 1 Dispel Magic removes one effect, which is all there is to remove. Rank 2 costs the
    // same, but if a bot has it, it is guaranteed to have rank 1 (but not vice versa).
    uint32 const spellId = Id(bot->getClass() == CLASS_PALADIN ?
        SwpSpells::SPELL_CLEANSE : SwpSpells::SPELL_DISPEL_MAGIC_RANK_1);

    return IsInSpellReach(bot, target, spellId) && botAI->CanCastSpell(spellId, target) &&
        botAI->CastSpell(spellId, target);
}
