/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaTremor.h"
#include "Spell.h"
#include "UldScripts.h"

namespace UldFreya
{
Spell* TremorOf(Player* bot)
{
    Unit* freya = Hostile(bot, NPC_FREYA);
    Spell* cast = freya && freya->HasUnitState(UNIT_STATE_CASTING) ? freya->GetCurrentSpell(CURRENT_GENERIC_SPELL)
                                                                   : nullptr;
    return cast && (cast->m_spellInfo->Id == SPELL_FREYA_GROUND_TREMOR_10 ||
                    cast->m_spellInfo->Id == SPELL_FREYA_GROUND_TREMOR_25)
               ? cast
               : nullptr;
}

bool CastingIntoTremor(Player* bot)
{
    return bot->HasUnitState(UNIT_STATE_CASTING) && !ChannelsArmy(bot) && TremorOf(bot);
}

bool StopCastForTremor(Player* bot)
{
    if (!CastingIntoTremor(bot))
        return false;

    Spell* own = bot->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!own)
        own = bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL);

    if (!own || own->GetCastTimeRemaining() < TremorOf(bot)->GetCastTimeRemaining())
        return false;

    bot->CastStop();
    return true;
}
}
