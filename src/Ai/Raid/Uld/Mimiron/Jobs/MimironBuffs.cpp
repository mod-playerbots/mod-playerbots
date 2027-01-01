/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironBuffs.h"
#include "BossAuraTriggers.h"
#include "Playerbots.h"
#include <algorithm>

namespace UldMimiron
{
namespace
{
constexpr uint32 FROST_RESISTANCE_RANKS[] = {
    SPELL_FROST_RESISTANCE_AURA_RANK_5, SPELL_FROST_RESISTANCE_AURA_RANK_4, SPELL_FROST_RESISTANCE_AURA_RANK_3,
    SPELL_FROST_RESISTANCE_AURA_RANK_2, SPELL_FROST_RESISTANCE_AURA_RANK_1};

Player* FrostResistancePaladin(Player* bot)
{
    if (!ViewOf(bot).firefighter || !ViewOf(bot).Phase3())
        return nullptr;

    std::vector<Player*> paladins = LivingRaiders(bot);
    std::erase_if(paladins, [](Player* member) { return member->getClass() != CLASS_PALADIN; });
    auto fire = std::ranges::find_if(
        paladins,
        [](Player* member) { return AiOf(member) && AiOf(member)->HasStrategy("rfire", BotState::BOT_STATE_COMBAT); });
    if (fire == paladins.end())
        fire = paladins.begin();

    return Lowest(
        paladins,
        [&](Player* member)
        {
            return member != *fire && AiOf(member) &&
                   std::ranges::any_of(FROST_RESISTANCE_RANKS,
                                       [member](uint32 rank) { return member->HasActiveSpell(rank); });
        },
        [](Player* member) { return PlayerbotAI::IsTank(member) ? 0 : PlayerbotAI::IsHeal(member) ? 2 : 1; });
}
}

bool HoldsFrostResistance(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && FrostResistancePaladin(bot) == bot;
}

bool FrostResistanceDue(Player* bot)
{
    return bot->getClass() == CLASS_PALADIN && !AiOf(bot)->HasAura("frost resistance aura", bot) &&
           HoldsFrostResistance(bot);
}

bool CastFrostResistance(Player* bot)
{
    return AiOf(bot)->DoSpecificAction("frost resistance aura", Event(), true);
}
}
