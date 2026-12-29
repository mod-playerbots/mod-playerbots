/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsActions.h"
#include "FactionChampionsCounterspell.h"
#include "FactionChampionsDefenceGrip.h"
#include "FactionChampionsTargets.h"
#include "Pet.h"
#include "Playerbots.h"
#include "SpellMgr.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCFactionChampionsFight;

bool FactionChampionsAntiFearAction::FearWindowActive() { return FactionChampionsFearWindowActive(botAI); }

bool FactionChampionsFocusPriorityAction::Execute(Event /*event*/)
{
    return AttackDirect(FactionChampionsKillTarget(botAI));
}

bool FactionChampionsCounterspellKillTargetAction::Execute(Event /*event*/)
{
    Unit* killTarget = FactionChampionsKillTarget(botAI);
    return killTarget && botAI->CastSpell("counterspell", killTarget);
}

bool FactionChampionsCounterspellKillTargetAction::isUseful() { return FactionChampionsCounterspellDuty(botAI); }

bool FactionChampionsPetAutocastAction::Execute(Event /*event*/)
{
    bool enable = false;
    uint32 const spellId = FactionChampionsPetAutocastToggle(botAI, enable);
    Pet* pet = bot->GetPet();
    if (spellId && pet)
        if (SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId))
            pet->ToggleAutocast(info, enable);

    return false;
}

bool FactionChampionsHealerCombatAction::Execute(Event /*event*/)
{
    botAI->ChangeEngine(BOT_STATE_COMBAT);
    return true;
}
