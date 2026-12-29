/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsTriggers.h"
#include "FactionChampionsCounterspell.h"
#include "FactionChampionsDefenceGrip.h"
#include "FactionChampionsTargets.h"
#include "Playerbots.h"
#include "RaidDirectTargeting.h"
#include "ToCEncounterGate.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCFactionChampionsFight;

bool FactionChampionsAntiFearTrigger::FearWindowActive() { return FactionChampionsFearWindowActive(botAI); }

bool FactionChampionsShouldFocusTrigger::IsActive()
{
    if (!FactionChampionsFocusBot(botAI))
        return false;

    Unit* killTarget = FactionChampionsKillTarget(botAI);
    return killTarget &&
           (AI_VALUE(Unit*, "current target") != killTarget || RaidPetOffPick(botAI, killTarget));
}

bool FactionChampionsKillTargetHealingTrigger::IsActive() { return FactionChampionsCounterspellDuty(botAI); }

bool FactionChampionsPetAutocastTrigger::IsActive()
{
    bool enable = false;
    return FactionChampionsPetAutocastToggle(botAI, enable) != 0;
}

bool FactionChampionsHealerCombatTrigger::IsActive()
{
    return botAI->GetState() == BOT_STATE_NON_COMBAT && bot->IsAlive() && bot->IsInCombat() &&
           PlayerbotAI::IsHeal(bot) && ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions);
}
