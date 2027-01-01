/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxInterrupts.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "VezaxCommon.h"
#include <algorithm>

namespace UldVezax
{
namespace
{
char const* ReadyInterrupt(Player* bot, Unit* target)
{
    static char const* const interrupts[] = {"kick",       "pummel",      "shield bash",    "counterspell",
                                             "wind shear", "mind freeze", "silencing shot", "spell lock"};
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    for (char const* interrupt : interrupts)
        if (botAI && SpellInReach(bot, interrupt, target) && botAI->CanCastSpell(interrupt, target))
            return interrupt;

    return nullptr;
}
}

bool SearingFlamesInterruptDue(Player* bot)
{
    Unit* vezax = ViewOf(bot).vezax;
    Spell* spell =
        vezax && vezax->HasUnitState(UNIT_STATE_CASTING) ? vezax->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    if (!spell || spell->m_spellInfo->Id != SPELL_VEZAX_SEARING_FLAMES || !ReadyInterrupt(bot, vezax))
        return false;

    return std::ranges::none_of(LivingRaiders(bot), [&](Player* member)
                                { return member->GetGUID() < bot->GetGUID() && ReadyInterrupt(member, vezax); });
}

bool InterruptSearingFlames(Player* bot)
{
    Unit* vezax = ViewOf(bot).vezax;
    char const* interrupt = vezax ? ReadyInterrupt(bot, vezax) : nullptr;
    return interrupt && AiOf(bot)->CastSpell(interrupt, vezax);
}
}
