/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimCooldowns.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "ThorimBalcony.h"
#include "ThorimColossus.h"
#include "ThorimSquads.h"
#include "Trigger.h"

namespace UldThorim
{
namespace
{
char const* ClassCooldown(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_WARRIOR:
            return "bladestorm";
        case CLASS_DRUID:
            return "starfall";
        case CLASS_ROGUE:
            return "cold blood";
        case CLASS_HUNTER:
            return "kill command";
        case CLASS_SHAMAN:
            return "feral spirit";
        case CLASS_DEATH_KNIGHT:
            return "empower rune weapon";
        default:
            return nullptr;
    }
}

bool TriggerActive(Player* bot, char const* name)
{
    Trigger* trigger = AiOf(bot)->GetAiObjectContext()->GetTrigger(name);
    return trigger && trigger->IsActive();
}

bool RotationWantsCooldown(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_DRUID:
            return bot->GetShapeshiftForm() == FORM_MOONKIN && AiOf(bot)->HasStrategy("aoe", BOT_STATE_COMBAT);
        case CLASS_ROGUE:
            return TriggerActive(bot, "envenom");
        case CLASS_DEATH_KNIGHT:
            return TriggerActive(bot, "no rune");
        default:
            return true;
    }
}

bool HeldByThorimRules(Player* bot, Unit* giant)
{
    return ThorimBalconyHeld(bot) || (giant == GetThorimRunicColossus(bot) && ThorimBarrierBailLatched(bot)) ||
           (ThorimRunicSmashArmed(bot) && ThorimRunicSmashDodgeIndex(bot));
}
}

char const* GetThorimGiantCooldown(Player* bot)
{
    char const* name = ClassCooldown(bot);
    if (!name || !bot->IsAlive() || !IsRaidDpsBot(bot))
        return nullptr;

    Unit* giant = CurrentTargetOf(bot);
    if (!giant || !giant->IsAlive() || !giant->IsInCombat() ||
        (giant != GetThorimRunicColossus(bot) && giant != GetThorimAncientRuneGiant(bot)))
        return nullptr;

    uint32 const spellId = SpellIdOf(bot, name);
    if (!spellId || bot->GetSpellHistory()->HasCooldown(spellId))
        return nullptr;

    bool const inRange = PlayerbotAI::IsRanged(bot) ? bot->IsWithinCombatRange(giant, AiOf(bot)->GetRange("spell"))
                                                    : bot->IsWithinMeleeRange(giant);
    return inRange && ThorimGauntletSquadOnClock(bot) && PastThorimPortcullis(bot) && !HeldByThorimRules(bot, giant) &&
                   RotationWantsCooldown(bot)
               ? name
               : nullptr;
}

bool BurnThorimGiant(Player* bot)
{
    char const* cooldown = GetThorimGiantCooldown(bot);
    return cooldown && AiOf(bot)->DoSpecificAction(cooldown, Event(), true);
}
}
