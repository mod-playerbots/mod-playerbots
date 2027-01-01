/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SethTriggers.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "SethShared.h"
#include "ThreatHelpers.h"

using namespace SethShared;
using namespace EncounterHelpers;

// Shared

bool SethekkHallsNoEncounterInProgressTrigger::IsActive()
{
    return !IsEncounterInProgress(bot, MAP_AUCHINDOUN_SETHEKK_HALLS);
}

// Trash

bool TimeLostControllerDropsCharmingTotemTrigger::IsActive()
{
    return IsMechanicTrackerBot(bot, MAP_AUCHINDOUN_SETHEKK_HALLS) &&
        FindThreatTarget(bot, "time-lost controller");
}

bool SethekkProphetCastsFearTrigger::IsActive()
{
    if (bot->getClass() != CLASS_SHAMAN)
        return false;

    if (!FindThreatTarget(bot, "sethekk prophet"))
        return false;

    return !AI_VALUE2(bool, "has totem", "tremor totem");
}

// Darkweaver Syth

bool DarkweaverSythBossSummonsElementalsTrigger::IsActiveInEncounter()
{
    return IsMechanicTrackerBot(bot, MAP_AUCHINDOUN_SETHEKK_HALLS);
}

// Anzu

bool AnzuEncounterHasTwoPhasesTrigger::IsActiveInEncounter()
{
    return IsMechanicTrackerBot(bot, MAP_AUCHINDOUN_SETHEKK_HALLS);
}

bool AnzuBirdSpiritsProvideBuffsTrigger::IsActiveInEncounter()
{
    return bot->getClass() == CLASS_DRUID && PlayerbotAI::IsHeal(bot) &&
        !bot->HasAura(Id(SethSpells::SPELL_SPELL_BOMB));
}

// Talon King Ikiss

bool TalonKingIkissShouldBeTankedTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    Unit* ikiss = GetEncounterBoss();
    return ikiss && ikiss->GetVictim() == bot && bot->IsWithinMeleeRange(ikiss);
}

bool TalonKingIkissRangedShouldStayNearTankTrigger::IsActiveInEncounter()
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    Unit* ikiss = GetEncounterBoss();
    return ikiss && !ikiss->HasAura(Id(SethSpells::SPELL_ARCANE_BUBBLE)) &&
        bot->IsWithinLOSInMap(ikiss);
}

bool TalonKingIkissBossCastingArcaneExplosionTrigger::IsActiveInEncounter()
{
    // Arcane Bubble goes up 1s before Ikiss starts casting Arcane Explosion and ends 2s after the
    // cast completes. He resumes chasing 1s before the bubble ends, so stop hiding once he has a
    // victim, or bots would run around the pillar ahead of him and then double back.
    Unit* ikiss = GetEncounterBoss();
    return ikiss && !ikiss->GetVictim() &&
        ikiss->HasAura(Id(SethSpells::SPELL_ARCANE_BUBBLE));
}

bool TalonKingIkissOutOfLosTrigger::IsActiveInEncounter()
{
    Unit* ikiss = GetEncounterBoss();
    return ikiss && !ikiss->HasAura(Id(SethSpells::SPELL_ARCANE_BUBBLE)) &&
        !bot->IsWithinLOSInMap(ikiss);
}
