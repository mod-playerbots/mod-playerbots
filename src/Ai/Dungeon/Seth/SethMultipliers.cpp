/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SethMultipliers.h"
#include "ChooseTargetActions.h"
#include "EncounterHelpers.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "Playerbots.h"
#include "ReachTargetActions.h"
#include "SethActions.h"
#include "SethShared.h"
#include "ShamanActions.h"
#include "ThreatHelpers.h"

using namespace SethShared;
using namespace EncounterHelpers;

// Trash

float SethekkProphetKeepTremorTotemMultiplier::GetValue(Action* action)
{
    if (botAI->GetState() == BOT_STATE_NON_COMBAT)
        return 1.0f;

    if (bot->getClass() != CLASS_SHAMAN)
        return 1.0f;

    if (!dynamic_cast<CastStrengthOfEarthTotemAction*>(action) &&
        !dynamic_cast<SetStrengthOfEarthTotemAction*>(action) &&
        !dynamic_cast<CastStoneskinTotemAction*>(action) &&
        !dynamic_cast<SetStoneskinTotemAction*>(action) &&
        !dynamic_cast<CastStoneclawTotemAction*>(action) &&
        !dynamic_cast<CastEarthbindTotemAction*>(action) &&
        !dynamic_cast<SetEarthbindTotemAction*>(action))
    {
        return 1.0f;
    }

    return FindThreatTarget(bot, "sethekk prophet") ? 0.0f : 1.0f;
}

// Anzu

// This isn't gated on the encounter because Spell Bomb can outlast Anzu.
float AnzuControlSpellCastingWithSpellBombMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<CastSpellAction*>(action))
        return 1.0f;

    if (bot->getPowerType() != POWER_MANA || PlayerbotAI::IsTank(bot))
        return 1.0f;

    if (!bot->HasAura(Id(SethSpells::SPELL_SPELL_BOMB)))
        return 1.0f;

    if (PlayerbotAI::IsDps(bot))
        return 0.0f;

    // For healer
    constexpr float needHealHealthPct = 50.0f;
    Player* mainTank = GetGroupMainTank(bot);
    return mainTank && mainTank->GetHealthPct() > needHealHealthPct ? 0.0f : 1.0f;
}

// Talon King Ikiss

float TalonKingIkissDelayBloodlustAndHeroismMultiplier::GetValueInEncounter(Action* action)
{
    if (bot->getClass() != CLASS_SHAMAN)
        return 1.0f;

    if (!dynamic_cast<CastHeroismAction*>(action) &&
        !dynamic_cast<CastBloodlustAction*>(action))
    {
        return 1.0f;
    }

    Unit* ikiss = GetEncounterBoss();
    return !ikiss || ikiss->GetHealthPct() > BOSS_ENGAGED_HEALTH_PCT ? 0.0f : 1.0f;
}

float TalonKingIkissControlMovementMultiplier::GetValueInEncounter(Action* action)
{
    if (IsBlinkOrDisengage(bot, action) || dynamic_cast<FleeAction*>(action))
        return 0.0f;

    // Block disperse, but not the subclasses that turn Ikiss and get melee behind him.
    if (dynamic_cast<CombatFormationMoveAction*>(action) &&
        !dynamic_cast<TankFaceAction*>(action) &&
        !dynamic_cast<SetBehindTargetAction*>(action))
    {
        return 0.0f;
    }

    // During Arcane Explosion, don't execute any movements other than breaking line of sight.
    if (!dynamic_cast<MovementAction*>(action) &&
        !dynamic_cast<CastReachTargetSpellAction*>(action))
    {
        return 1.0f;
    }

    if (dynamic_cast<TalonKingIkissLosArcaneExplosionAction*>(action))
        return 1.0f;

    Unit* ikiss = GetEncounterBoss();
    return ikiss && ikiss->HasAura(Id(SethSpells::SPELL_ARCANE_BUBBLE)) ? 0.0f : 1.0f;
}

// Keep bots in their combat engine during the whole encounter. They would otherwise switch into
// their non-combat engines when breaking line of sight for Arcane Explosion.
float TalonKingIkissDontDropTargetMultiplier::GetValueInEncounter(Action* action)
{
    return dynamic_cast<DropTargetAction*>(action) ? 0.0f : 1.0f;
}
