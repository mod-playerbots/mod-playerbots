/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsDefenceInterrupts.h"

#include <algorithm>
#include <array>
#include <vector>

#include "FactionChampionsCommon.h"
#include "Pet.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

namespace ToCFactionChampionsFight
{
namespace
{
constexpr char const* MELEE_INTERRUPTS[] = {"kick", "pummel", "shield bash", "mind freeze"};
constexpr char const* RANGED_INTERRUPTS[] = {"counterspell", "wind shear", "silence", "strangulate",
                                             "silencing shot"};
constexpr std::array<uint32, 2> SPELL_LOCK_RANKS = {19647, 19244};
constexpr float SPELL_LOCK_RANGE = 30.0f;

char const* ReadyMeleeInterrupt(Player* player, PlayerbotAI* botAI, Unit* warlock)
{
    if (!player->IsWithinMeleeRange(warlock))
        return nullptr;

    for (char const* name : MELEE_INTERRUPTS)
    {
        uint32 const id = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
        if (id && player->HasSpell(id) && !player->GetSpellHistory()->HasCooldown(id))
            return name;
    }

    return nullptr;
}

char const* ReadyRangedInterrupt(Player* player, PlayerbotAI* botAI, Unit* warlock)
{
    if (MidCast(player))
        return nullptr;

    for (char const* name : RANGED_INTERRUPTS)
    {
        uint32 const id = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
        SpellInfo const* info = id ? sSpellMgr->GetSpellInfo(id) : nullptr;
        if (info && player->HasSpell(id) && !player->GetSpellHistory()->HasCooldown(id) &&
            player->IsWithinCombatRange(warlock, info->GetMaxRange(false, player)) &&
            player->IsWithinLOSInMap(warlock))
            return name;
    }

    Pet* pet = player->GetPet();
    if (pet && pet->IsAlive() && !pet->HasUnitState(UNIT_STATE_LOST_CONTROL))
        for (uint32 rank : SPELL_LOCK_RANKS)
            if (pet->HasSpell(rank) && !pet->GetSpellHistory()->HasCooldown(rank) &&
                pet->IsWithinCombatRange(warlock, SPELL_LOCK_RANGE))
                return "spell lock";

    return nullptr;
}

KickDuty ElectChannelKicker(std::vector<Member> const& members, Unit* warlock)
{
    KickDuty best;
    float bestDistance = 0.0f;
    for (bool melee : {false, true})
    {
        for (Member const& member : members)
        {
            Player* player = member.player;
            PlayerbotAI* memberAI = GET_PLAYERBOT_AI(player);
            if (!memberAI || !InControl(player))
                continue;

            char const* spell = melee ? ReadyMeleeInterrupt(player, memberAI, warlock)
                                      : ReadyRangedInterrupt(player, memberAI, warlock);
            float const distance = player->GetExactDist2d(warlock);
            if (spell && (best.bot.IsEmpty() || distance < bestDistance))
            {
                best = {player->GetGUID(), spell, melee};
                bestDistance = distance;
            }
        }

        if (!best.bot.IsEmpty())
            break;
    }

    return best;
}
}

KickDuty KeepOrElectKicker(FactionChampionsDefenceState& state, std::vector<Member> const& members, Unit* warlock)
{
    auto const held = state.kicks.find(warlock->GetGUID());
    if (held != state.kicks.end())
    {
        ObjectGuid const bot = held->second.bot;
        auto const holder = std::find_if(members.begin(), members.end(),
                                         [bot](Member const& member) { return member.player->GetGUID() == bot; });
        PlayerbotAI* holderAI = holder != members.end() ? GET_PLAYERBOT_AI(holder->player) : nullptr;
        if (holderAI && InControl(holder->player))
        {
            Player* player = holder->player;
            char const* spell = held->second.melee ? ReadyMeleeInterrupt(player, holderAI, warlock)
                                                   : ReadyRangedInterrupt(player, holderAI, warlock);
            if (spell)
                return {player->GetGUID(), spell, held->second.melee};
        }
    }

    return ElectChannelKicker(members, warlock);
}

Unit* FactionChampionsChannelInterruptTarget(PlayerbotAI* botAI, char const*& spell)
{
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    if (!state)
        return nullptr;

    Player* bot = botAI->GetBot();
    for (auto const& kick : state->kicks)
    {
        if (kick.second.bot != bot->GetGUID())
            continue;

        spell = kick.second.spell;
        return AliveCreature(bot, kick.first);
    }

    return nullptr;
}
}
