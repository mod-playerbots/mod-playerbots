/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxHolds.h"

#include "AiObjectContext.h"
#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "UldHardMode.h"
#include "VezaxState.h"

#include <algorithm>
#include <list>

namespace UldVezax
{
namespace
{
bool VezaxLiveVaporNear(Unit* centre)
{
    std::list<Creature*> vapors;
    centre->GetCreatureListWithEntryInGrid(vapors, NPC_VEZAX_SARONITE_VAPORS, ULDUAR_VEZAX_VAPOR_AREA_CLEARANCE);
    return std::any_of(vapors.begin(), vapors.end(), [](Creature* vapor) { return vapor->IsAlive(); });
}
}

bool VezaxHardModePending(PlayerbotAI* botAI)
{
    if (!IsVezaxHardModeActive(botAI) || !VezaxEncounterActive(botAI))
        return false;

    VezaxEncounterState const* state = VezaxStateOf(botAI);
    return !state || (!state->vaporKilled && !state->animusSummoned);
}

bool VezaxDamageHeld(PlayerbotAI* botAI)
{
    if (!IsVezaxHardModeActive(botAI))
        return false;

    Player* bot = botAI->GetBot();
    bool const tank = PlayerbotAI::IsTank(bot);
    float const line = tank ? ULDUAR_VEZAX_TANK_HOLD_HEALTH_PCT : ULDUAR_VEZAX_HOLD_HEALTH_PCT;
    Unit* vezax = GetVezax(botAI);
    bool const held = vezax && VezaxHardModePending(botAI) && !vezax->HasAura(SPELL_VEZAX_SARONITE_BARRIER) &&
                      vezax->GetHealthPct() <= line;

    return held;
}

bool VezaxVaporInAreaReach(PlayerbotAI* botAI)
{
    if (!VezaxHardModePending(botAI))
        return false;

    Player* bot = botAI->GetBot();
    if (VezaxLiveVaporNear(bot))
        return true;

    Unit* target = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    return target && target != bot && VezaxLiveVaporNear(target);
}

bool VezaxHarmfulCastOn(Spell const* spell, Unit* vezax)
{
    return spell && spell->m_targets.GetUnitTargetGUID() == vezax->GetGUID() && !spell->GetSpellInfo()->IsPositive();
}

bool IsVezaxHoldTargetDue(PlayerbotAI* botAI)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!VezaxEncounterActive(botAI))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return true;

    return target->GetEntry() != NPC_VEZAX && target->GetEntry() != NPC_VEZAX_SARONITE_ANIMUS;
}

bool IsVezaxDamageHoldDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsVezaxHardModeActive(botAI))
        return false;

    if (!VezaxDamageHeld(botAI))
    {
        for (Unit* controlled : bot->m_Controlled)
        {
            Creature* pet = controlled->ToCreature();
            if (pet && pet->HasReactState(REACT_PASSIVE) && VezaxIsHushedPet(pet))
                return true;
        }

        return false;
    }

    Unit* vezax = GetVezax(botAI);
    if (!vezax)
        return false;

    if (bot->GetVictim() == vezax)
        return true;

    for (CurrentSpellTypes const type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL, CURRENT_AUTOREPEAT_SPELL})
        if (VezaxHarmfulCastOn(bot->GetCurrentSpell(type), vezax))
            return true;

    for (Unit* controlled : bot->m_Controlled)
    {
        Creature* pet = controlled->ToCreature();
        if (pet && !pet->IsTotem() && (!pet->HasReactState(REACT_PASSIVE) || pet->GetVictim() == vezax))
            return true;
    }

    return false;
}
}
