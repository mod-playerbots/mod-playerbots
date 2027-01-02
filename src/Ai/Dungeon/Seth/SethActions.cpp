/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SethActions.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "RtiTargetValue.h"
#include "SethShared.h"
#include "ThreatHelpers.h"
#include <array>
#include <cmath>

using namespace SethShared;
using namespace EncounterHelpers;

// Shared

bool SethekkHallsResetEncounterStatesAction::Execute(Event /*event*/)
{
    bool reset = false;

    Action* ikissTankAction = context->GetAction("talon king ikiss position tank near pillar");
    if (ikissTankAction && static_cast<TalonKingIkissPositionTankNearPillarAction*>(
            ikissTankAction)->ResetPillarPositionReached())
    {
        reset = true;
    }

    if (!IsMechanicTrackerBot(bot, MAP_AUCHINDOUN_SETHEKK_HALLS))
        return reset;

    reset |= ClearStrategyTargetIcon(bot, RtiTargetValue::skullIndex, {
        Id(SethNpcs::NPC_DARKWEAVER_SYTH),
        Id(SethNpcs::NPC_ANZU),
    });

    return reset;
}

// Trash

bool TimeLostControllerMarkCharmingTotemAction::Execute(Event /*event*/)
{
    Unit* totem = bot->FindNearestCreature(
        Id(SethNpcs::NPC_CHARMING_TOTEM), CHARMING_TOTEM_SEARCH_RADIUS);
    return totem && MarkTargetWithSkull(bot, totem);
}

bool SethekkProphetSetTremorTotemAction::Execute(Event /*event*/)
{
    return botAI->CanCastSpell(Id(SethSpells::SPELL_TREMOR_TOTEM), bot) &&
        botAI->CastSpell(Id(SethSpells::SPELL_TREMOR_TOTEM), bot);
}

// Darkweaver Syth

// Kill the elementals first, except when Syth is almost dead.
bool DarkweaverSythMarkTargetAction::Execute(Event /*event*/)
{
    Unit* syth = GetSethBoss(bot, SethBosses::DATA_DARKWEAVER_SYTH);
    if (!syth)
        return false;

    if (syth->GetHealthPct() <= BOSS_BURN_HEALTH_PCT)
        return MarkTargetWithSkull(bot, syth);

    static constexpr std::array elementals = {
        "syth frost elemental",
        "syth shadow elemental",
        "syth arcane elemental",
        "syth fire elemental",
    };

    for (auto const& name : elementals)
    {
        if (Unit* elemental = FindThreatTarget(bot, name))
            return MarkTargetWithSkull(bot, elemental);
    }

    return false;
}

// Anzu

bool AnzuAlternateMarksOnBossAction::Execute(Event /*event*/)
{
    Unit* anzu = GetSethBoss(bot, SethBosses::DATA_ANZU);
    if (!anzu)
        return false;

    if (anzu->HasAura(Id(SethSpells::SPELL_BANISH_ANZU)))
        return MarkTargetWithMoon(bot, anzu);

    return MarkTargetWithSkull(bot, anzu);
}

// Spell Bomb must be checked in this action, not its trigger, because the aura can land while the
// action is queued.
bool AnzuCastHealOverTimeSpellOnBirdSpiritAction::isUseful()
{
    return !bot->HasAura(Id(SethSpells::SPELL_SPELL_BOMB));
}

// Priority: Falcon (haste) -> Hawk (damage reduction) -> Eagle (damage all enemies).
bool AnzuCastHealOverTimeSpellOnBirdSpiritAction::Execute(Event /*event*/)
{
    static constexpr std::array spiritEntries = {
        Id(SethNpcs::NPC_FALCON_SPIRIT),
        Id(SethNpcs::NPC_HAWK_SPIRIT),
        Id(SethNpcs::NPC_EAGLE_SPIRIT),
    };

    constexpr uint32 rejuvenation = Id(SethSpells::SPELL_REJUVENATION_RANK_1);
    SpellReach const reach = GetSpellReach(bot, rejuvenation);

    Creature* targetSpirit = nullptr;
    for (uint32 entry : spiritEntries)
    {
        Creature* spirit = bot->FindNearestCreature(entry, BIRD_SPIRIT_SEARCH_RADIUS);
        if (spirit && IsInSpellReach(bot, spirit, reach) && !spirit->GetAuraEffect(
                SPELL_AURA_PERIODIC_HEAL, SPELLFAMILY_DRUID, REJUVENATION_SPELL_ICON_ID, 0))
        {
            targetSpirit = spirit;
            break;
        }
    }

    return targetSpirit && botAI->CanCastSpell(rejuvenation, targetSpirit) &&
        botAI->CastSpell(rejuvenation, targetSpirit);
}

// Talon King Ikiss

bool TalonKingIkissPositionTankNearPillarAction::Execute(Event /*event*/)
{
    Unit* ikiss = GetSethBoss(bot, SethBosses::DATA_IKISS);
    if (!ikiss || _hasReachedPillarPosition)
        return false;

    float stepX;
    float stepY;
    bool backwards;
    if (!GetStepToPosition(
            bot, PILLAR_POSITION, IKISS_ARRIVAL_DISTANCE, ikiss, stepX, stepY, backwards))
    {
        _hasReachedPillarPosition = true;
        return false;
    }

    return MoveTo(
        MAP_AUCHINDOUN_SETHEKK_HALLS, stepX, stepY, bot->GetPositionZ(), false, false,
        false, false, MovementPriority::MOVEMENT_COMBAT, true, backwards);
}

bool TalonKingIkissRangedMoveNearTankAction::Execute(Event /*event*/)
{
    Unit* ikiss = GetSethBoss(bot, SethBosses::DATA_IKISS);
    if (!ikiss || !ikiss->GetVictim())
        return false;

    Player* victim = ikiss->GetVictim()->ToPlayer();
    if (!victim || bot->GetExactDist2d(victim) <= IKISS_RANGED_MAX_DISTANCE)
        return false;

    float const angle = victim->GetAngle(bot);
    float const destX = victim->GetPositionX() + std::cos(angle) * IKISS_RANGED_DISTANCE;
    float const destY = victim->GetPositionY() + std::sin(angle) * IKISS_RANGED_DISTANCE;

    return MoveTo(
        MAP_AUCHINDOUN_SETHEKK_HALLS, destX, destY, victim->GetPositionZ(), false, false,
        false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}

bool TalonKingIkissLosArcaneExplosionAction::Execute(Event /*event*/)
{
    float const distToPillar = bot->GetExactDist2d(PILLAR_CENTER);
    bool const isOnRing =
        distToPillar >= PILLAR_RING_MIN_RADIUS && distToPillar <= PILLAR_RING_MAX_RADIUS;

    return isOnRing ? MoveAroundPillar() : MoveToPillarRing(distToPillar);
}

bool TalonKingIkissLosArcaneExplosionAction::MoveToPillarRing(float distToPillar)
{
    float const targetRadius = distToPillar < PILLAR_RING_MIN_RADIUS ?
        PILLAR_RING_INNER_JOIN_RADIUS : PILLAR_RING_OUTER_JOIN_RADIUS;
    float const botAngle = PILLAR_CENTER.GetAngle(bot);
    float const destX = PILLAR_CENTER.GetPositionX() + targetRadius * std::cos(botAngle);
    float const destY = PILLAR_CENTER.GetPositionY() + targetRadius * std::sin(botAngle);

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_AUCHINDOUN_SETHEKK_HALLS, destX, destY, bot->GetPositionZ(), false, false,
        false, false, MovementPriority::MOVEMENT_FORCED, true, false);
}

// Run to the opposite side of the pillar from Ikiss.
bool TalonKingIkissLosArcaneExplosionAction::MoveAroundPillar()
{
    Unit* ikiss = GetSethBoss(bot, SethBosses::DATA_IKISS);
    if (!ikiss)
        return false;

    float const targetAngle = PILLAR_CENTER.GetAngle(ikiss) + static_cast<float>(M_PI);
    float stepX;
    float stepY;
    if (!GetStepAroundPillar(bot, targetAngle, stepX, stepY))
        return false;

    bot->InterruptSpell(CURRENT_CHANNELED_SPELL);
    return MoveTo(
        MAP_AUCHINDOUN_SETHEKK_HALLS, stepX, stepY, bot->GetPositionZ(), false, false,
        false, false, MovementPriority::MOVEMENT_FORCED, true, false);
}

// If the bot is near the pillar (within PILLAR_CIRCLING_MAX_RADIUS), circle around it to Ikiss's
// side. If the bot is farther away, or if something else is in the way, path to him.
bool TalonKingIkissMoveWithinLosAction::Execute(Event /*event*/)
{
    Unit* ikiss = GetSethBoss(bot, SethBosses::DATA_IKISS);
    if (!ikiss)
        return false;

    float stepX;
    float stepY;
    bool const canCirclePillar =
        bot->GetExactDist2d(PILLAR_CENTER) <= PILLAR_CIRCLING_MAX_RADIUS &&
        GetStepAroundPillar(bot, PILLAR_CENTER.GetAngle(ikiss), stepX, stepY);

    if (!canCirclePillar &&
        !GetPathStepTowardUnit(
            bot, ikiss, IKISS_ARRIVAL_DISTANCE, PATH_STEP_DISTANCE, stepX, stepY))
    {
        return false;
    }

    return MoveTo(
        MAP_AUCHINDOUN_SETHEKK_HALLS, stepX, stepY, bot->GetPositionZ(), false, false,
        false, false, MovementPriority::MOVEMENT_COMBAT, true, false);
}
