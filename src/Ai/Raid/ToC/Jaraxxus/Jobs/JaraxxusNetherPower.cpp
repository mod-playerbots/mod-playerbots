/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JaraxxusNetherPower.h"

#include <algorithm>

#include "Playerbots.h"
#include "SpellAuras.h"
#include "JaraxxusHealing.h"
#include "JaraxxusState.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCJaraxxus
{
namespace
{
bool IsNonHealingRemover(Player* player)
{
    switch (player->getClass())
    {
        case CLASS_MAGE:
            return true;
        case CLASS_PRIEST:
        case CLASS_SHAMAN:
            return !PlayerbotAI::IsHeal(player);
        default:
            return false;
    }
}
}

bool JaraxxusHasNetherPower(Unit* jaraxxus)
{
    if (!jaraxxus)
        return false;

    return jaraxxus->HasAura(SPELL_NETHER_POWER_10N) ||
           jaraxxus->HasAura(SPELL_NETHER_POWER_10H) ||
           jaraxxus->HasAura(SPELL_NETHER_POWER_25N) ||
           jaraxxus->HasAura(SPELL_NETHER_POWER_25H);
}

uint32 JaraxxusNetherPowerStacks(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!StateOf(bot))
        return 0;

    uint32 stacks = 0;
    if (Unit* boss = FindJaraxxus(bot))
    {
        for (uint32 spellId :
             {SPELL_NETHER_POWER_10N, SPELL_NETHER_POWER_25N, SPELL_NETHER_POWER_10H, SPELL_NETHER_POWER_25H})
        {
            if (Aura* aura = boss->GetAura(spellId))
            {
                stacks = aura->GetStackAmount();
                break;
            }
        }
    }

    return stacks;
}

bool JaraxxusIsNetherPowerRemover(Player* bot)
{
    if (!StateOf(bot))
        return false;

    if (IsNonHealingRemover(bot))
        return true;

    uint8 const botClass = bot->getClass();
    if (botClass != CLASS_PRIEST && botClass != CLASS_SHAMAN)
        return false;

    thread_local ToCGroupMemo<bool> nonHealingRemover;
    bool const covered = nonHealingRemover.Get(bot, [bot](bool& any)
    {
        std::vector<Player*> const members = AliveMembersOnMap(bot);
        any = std::any_of(members.begin(), members.end(), IsNonHealingRemover);
    });
    if (covered)
        return false;

    return !IncinerateFleshTargetFor(bot);
}
}
