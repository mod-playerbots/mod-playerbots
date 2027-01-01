/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GruulTriggers.h"
#include "EncounterHelpers.h"
#include "GruulHelpers.h"
#include "Playerbots.h"

using namespace GruulHelpers;
using namespace EncounterHelpers;

// Shared

bool GruulsLairNoEncounterInProgressTrigger::IsActive()
{
    return !IsEncounterInProgress(bot, MAP_GRUULS_LAIR);
}

bool GruulsLairClassRolesShouldBeAssignedTrigger::IsActive()
{
    return IsMechanicTrackerBot(bot, MAP_GRUULS_LAIR);
}

// High King Maulgar <Lord of the Ogres>

bool HighKingMaulgarThreeOgresNeedMeleeTanksTrigger::IsActiveInEncounter()
{
    if (IsBlindeyeTank(bot))
        return GetMaulgarCouncilMember(bot, GruulNpcs::NPC_BLINDEYE_THE_SEER);

    if (IsOlmTank(bot))
        return GetMaulgarCouncilMember(bot, GruulNpcs::NPC_OLM_THE_SUMMONER);

    return IsMaulgarTank(bot);
}

bool HighKingMaulgarKroshNeedsMageTankTrigger::IsActiveInEncounter()
{
    return IsKroshMageTank(botAI) && GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KROSH_FIREHAND);
}

bool HighKingMaulgarKigglerNeedsMoonkinTankTrigger::IsActiveInEncounter()
{
    return IsKigglerMoonkinTank(botAI) &&
        GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KIGGLER_THE_CRAZED);
}

bool HighKingMaulgarShouldAssignDpsPriorityTrigger::IsActiveInEncounter()
{
    if (PlayerbotAI::IsTank(bot))
    {
        if (IsMaulgarTank(bot))
            return false;

        if (IsOlmTank(bot))
            return !GetMaulgarCouncilMember(bot, GruulNpcs::NPC_OLM_THE_SUMMONER);

        if (IsBlindeyeTank(bot))
            return !GetMaulgarCouncilMember(bot, GruulNpcs::NPC_BLINDEYE_THE_SEER);

        return true;
    }

    // Without its second parameter (bySpec), IsTank is true for a bot only if it has a strategy of
    // STRATEGY_TYPE_TANK (i.e., the standard tank strategies). The mage and moonkin tanks don't, so
    // they need their own checks.
    if (IsKroshMageTank(botAI))
        return !GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KROSH_FIREHAND);

    if (IsKigglerMoonkinTank(botAI))
        return !GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KIGGLER_THE_CRAZED);

    return true;
}

bool HighKingMaulgarChannelingWhirlwindTrigger::IsActiveInEncounter()
{
    Unit* maulgar = GetEncounterBoss();
    if (!maulgar || !maulgar->HasAura(Id(GruulSpells::SPELL_WHIRLWIND)))
        return false;

    return !IsMaulgarTank(bot);
}

bool HighKingMaulgarShouldStandBackFromKroshTrigger::IsActiveInEncounter()
{
    if (PlayerbotAI::IsTank(bot) || IsKroshMageTank(botAI))
        return false;

    return GetMaulgarCouncilMember(bot, GruulNpcs::NPC_KROSH_FIREHAND);
}

bool HighKingMaulgarWildFelStalkerSpawnedTrigger::IsActiveInEncounter()
{
    return bot->getClass() == CLASS_WARLOCK && !GetWildFelStalkers(bot).empty();
}

bool HighKingMaulgarHunterShouldMisdirectTrigger::IsActiveInEncounter()
{
    if (bot->getClass() != CLASS_HUNTER || !CanUseMisdirection(bot))
        return false;

    Unit* blindeye = GetMaulgarCouncilMember(bot, GruulNpcs::NPC_BLINDEYE_THE_SEER);
    return blindeye && blindeye->GetHealthPct() > BLINDEYE_ENGAGED_HEALTH_PCT;
}

bool HighKingMaulgarPetShouldSwitchTargetTrigger::IsActiveInEncounter()
{
    Guardian* pet = bot->GetGuardianPet();
    if (!pet || !pet->IsAlive() || pet->HasReactState(REACT_PASSIVE))
        return false;

    Unit* target = GetMaulgarPetTarget(bot, pet);
    return target && pet->GetVictim() != target;
}

// Gruul the Dragonkiller

bool GruulTheDragonkillerShouldBeTankedTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsTank(bot);
}

bool GruulTheDragonkillerRangedShouldSpreadTrigger::IsActiveInEncounter()
{
    return PlayerbotAI::IsRanged(bot);
}

// The tank holding Gruul eats Cave Ins. Moving Gruul messes up the spread and endangers other bots.
bool GruulTheDragonkillerBotInCaveInTrigger::IsActiveInEncounter()
{
    Unit* gruul = GetEncounterBoss();
    return gruul && gruul->GetVictim() != bot && IsInCaveIn(botAI);
}

bool GruulTheDragonkillerIncomingShatterTrigger::IsActiveInEncounter()
{
    return HasGroundSlam(bot);
}
