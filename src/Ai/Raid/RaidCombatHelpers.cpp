/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RaidCombatHelpers.h"

#include <algorithm>
#include <cstring>
#include <iterator>

#include "Action.h"
#include "AiObjectContext.h"
#include "GenericSpellActions.h"
#include "Group.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidSplash.h"
#include "Unit.h"

namespace
{
bool OnInstanceOf(Player const* player, Player const* bot)
{
    return player && player->IsInWorld() && player->GetMapId() == bot->GetMapId() &&
           player->GetInstanceId() == bot->GetInstanceId();
}

bool HasTankSpec(Player* player)
{
    bool const tankClass = player->IsClass(CLASS_WARRIOR) || player->IsClass(CLASS_PALADIN) ||
                           player->IsClass(CLASS_DEATH_KNIGHT) || player->IsClass(CLASS_DRUID);
    return tankClass && PlayerbotAI::IsTank(player, true);
}
}  // namespace

bool IsRaidDpsBot(Player* bot)
{
    if (!bot)
        return false;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (botAI && (botAI->ContainsStrategy(STRATEGY_TYPE_TANK) || botAI->ContainsStrategy(STRATEGY_TYPE_HEAL)))
        return false;

    return !HasTankSpec(bot) && (botAI || !PlayerbotAI::IsHeal(bot, true));
}

Player* GetRaidLeaderOnInstance(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot)
        return nullptr;

    Player* master = botAI->GetMaster();
    if (OnInstanceOf(master, bot))
        return master;

    Group* group = bot->GetGroup();
    Player* leader = group ? ObjectAccessor::FindPlayer(group->GetLeaderGUID()) : nullptr;
    return OnInstanceOf(leader, bot) ? leader : nullptr;
}

bool IsRaidAreaDamage(PlayerbotAI* botAI, Action* action, RaidSplashCache& cache)
{
    // Heals count as area threat, so they go first
    RaidSplashCache::Facts const& facts = cache.Of(action);
    return !facts.heal && (facts.aoeThreat || facts.multiTarget || SpellSplashes(botAI, action, cache));
}

uint32 RaidSpellIdRef::Get(PlayerbotAI* botAI, CastSpellAction* cast)
{
    std::string const spell = cast->getSpell();
    if (!_value || spell != _spell)
    {
        _value = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell);
        _spell = spell;
    }

    return _value->Get();
}

bool CastRaidThroughputHeal(PlayerbotAI* botAI, Unit* target, std::function<bool(std::string const&)> const& skip)
{
    static char const* const heals[] = {
        "holy shock", "riptide", "swiftmend", "penance",
        "holy light", "greater heal", "healing wave", "nourish", "healing touch",
        "flash of light", "flash heal", "lesser healing wave", "regrowth",
        "renew", "rejuvenation", "lifebloom", "wild growth", "prayer of mending",
    };
    static char const* const hots[] = {"renew", "rejuvenation", "lifebloom", "wild growth", "prayer of mending"};

    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !target)
        return false;

    for (char const* heal : heals)
    {
        if (skip && skip(heal))
            continue;

        bool const hot = std::any_of(std::begin(hots), std::end(hots),
                                     [heal](char const* name) { return std::strcmp(heal, name) == 0; });
        if (hot)
        {
            uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", heal)->Get();
            if (spellId && target->HasAura(spellId, bot->GetGUID()))
                continue;
        }

        if (botAI->CanCastSpell(heal, target) && botAI->CastSpell(heal, target))
            return true;
    }

    return false;
}
