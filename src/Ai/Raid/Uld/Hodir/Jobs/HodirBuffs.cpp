/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirBuffs.h"
#include "BossAuraTriggers.h"
#include "HodirCommon.h"
#include "SpellAuras.h"
#include <algorithm>

namespace UldHodir
{
bool LustHeld(Player* bot)
{
    HodirView const& view = ViewOf(bot);
    Aura const* timer = view.engaged ? view.hodir->GetAura(SPELL_HODIR_SHATTER_CHEST_TIMER) : nullptr;
    return timer &&
           timer->GetMaxDuration() - timer->GetDuration() < static_cast<int32>(ULDUAR_HODIR_LUST_FALLBACK_MS) &&
           !NearestCreature(bot, bot, NPC_TOASTY_FIRE, ULDUAR_HODIR_ROOM_SEARCH_RADIUS);
}

bool HoldsFrostResistance(Player* bot)
{
    if (bot->getClass() != CLASS_PALADIN || !ViewOf(bot).engaged)
        return false;

    auto const knowsAura = [](Player* member)
    {
        static uint32 const ranks[] = {SPELL_FROST_RESISTANCE_AURA_RANK_5, SPELL_FROST_RESISTANCE_AURA_RANK_4,
                                       SPELL_FROST_RESISTANCE_AURA_RANK_3, SPELL_FROST_RESISTANCE_AURA_RANK_2,
                                       SPELL_FROST_RESISTANCE_AURA_RANK_1};
        return member->getClass() == CLASS_PALADIN && IsDutyBot(member) &&
               std::ranges::any_of(ranks, [member](uint32 rank) { return member->HasActiveSpell(rank); });
    };
    auto const tankThenDealer = [](Player* member)
    { return PlayerbotAI::IsTank(member) ? 0 : PlayerbotAI::IsHeal(member) ? 2 : 1; };
    return Lowest(LivingRaiders(bot), knowsAura, tankThenDealer) == bot;
}

bool FrostResistanceDue(Player* bot)
{
    return HoldsFrostResistance(bot) && !AiOf(bot)->HasAura("frost resistance aura", bot);
}

bool RaiseFrostResistance(Player* bot) { return AiOf(bot)->DoSpecificAction("frost resistance aura", Event(), true); }
}
