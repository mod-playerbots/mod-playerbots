/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyNature.h"

#include "Creature.h"
#include "Group.h"
#include "IronAssemblyCommon.h"
#include "IronAssemblyState.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidEncounter.h"
#include "TotemsShamanStrategy.h"
#include "UldEncounterGate.h"

#include <string>
#include <tuple>
#include <vector>

namespace UldIronAssembly
{
uint8 IronAssemblyResistWantedSchools(PlayerbotAI* botAI, uint8 /*previous*/)
{
    return BossStateGateLive(botAI, ULD_BOSS_ASSEMBLY) ? RAID_RESIST_NATURE : 0;
}

bool IsIronAssemblyNatureHunter(PlayerbotAI* botAI)
{
    return botAI && IsRaidResistHunterHolding(botAI, ULD_IRON_ASSEMBLY_RESIST_AURA);
}

uint32 IronAssemblyNatureTotemSpell(Player* bot)
{
    if (!bot)
        return 0;

    for (uint32 spellId : NATURE_RESISTANCE_TOTEM)
        if (bot->HasSpell(spellId))
            return spellId;

    return 0;
}

static std::string IronAssemblyAirTotemStrategy(PlayerbotAI* memberAI)
{
    static char const* const strategies[] = {"nature resistance", "wrath of air", "windfury", "grounding"};
    for (char const* strategy : strategies)
        if (memberAI->HasStrategy(strategy, BOT_STATE_COMBAT))
            return strategy;

    return "";
}

static Player* ElectIronAssemblyNatureTotemShaman(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    struct Shaman
    {
        Player* player;
        std::string air;
    };

    std::vector<Shaman> shamans;
    uint32 const instanceId = bot->GetInstanceId();
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        PlayerbotAI* memberAI = member ? GET_PLAYERBOT_AI(member) : nullptr;
        if (memberAI && member->getClass() == CLASS_SHAMAN && IronAssemblyMemberCounts(member, instanceId) &&
            IronAssemblyNatureTotemSpell(member))
            shamans.push_back({member, IronAssemblyAirTotemStrategy(memberAI)});
    }

    auto const rank = [](Shaman const& shaman)
    {
        return std::make_tuple(shaman.air == "nature resistance" ? 0 : 1,
                               PlayerbotAI::IsRanged(shaman.player) ? 0 : 1, shaman.player->GetGUID());
    };

    Shaman const* best = nullptr;
    for (Shaman const& shaman : shamans)
    {
        bool spare = shaman.air.empty() || shaman.air == "nature resistance";
        for (Shaman const& other : shamans)
            if (&other != &shaman && other.air == shaman.air)
                spare = true;

        if (spare && (!best || rank(shaman) < rank(*best)))
            best = &shaman;
    }

    return best ? best->player : nullptr;
}

static Player* HeldIronAssemblyNatureTotemShaman(IronAssemblyEncounterState const& state, Player* bot)
{
    ObjectGuid const held = state.natureTotemShaman;
    Player* holder = held ? ObjectAccessor::FindPlayer(held) : nullptr;
    return holder && holder->GetGroup() == bot->GetGroup() &&
                   IronAssemblyMemberCounts(holder, bot->GetInstanceId())
               ? holder
               : nullptr;
}

void ElectIronAssemblyNatureTotem(IronAssemblyEncounterState& state, Player* bot)
{
    if (HeldIronAssemblyNatureTotemShaman(state, bot) || FreshThisTick(state.natureTotemElectMs))
        return;

    Player* holder = ElectIronAssemblyNatureTotemShaman(bot);
    state.natureTotemShaman = holder ? holder->GetGUID() : ObjectGuid::Empty;
}

Player* IronAssemblyNatureTotemShaman(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    IronAssemblyEncounterState const* state = bot ? IronAssemblyStateOf(bot) : nullptr;
    return state ? HeldIronAssemblyNatureTotemShaman(*state, bot) : nullptr;
}

bool IsIronAssemblyNatureTotemShaman(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return bot && bot->getClass() == CLASS_SHAMAN && IronAssemblyFormationActive(botAI) &&
           IronAssemblyNatureTotemShaman(botAI) == bot;
}

IronAssemblyNatureTotemStep IronAssemblyNatureTotemNext(PlayerbotAI* botAI)
{
    if (!IsIronAssemblyNatureTotemShaman(botAI))
        return IronAssemblyNatureTotemStep::None;

    Player* bot = botAI->GetBot();
    uint32 const spellId = IronAssemblyNatureTotemSpell(bot);
    if (!spellId)
        return IronAssemblyNatureTotemStep::None;

    ActionButton const* button = bot->GetActionButton(TOTEM_BAR_SLOT_AIR);
    if (!button || button->GetType() != ACTION_BUTTON_SPELL || button->GetAction() != spellId)
        return IronAssemblyNatureTotemStep::SetButton;

    if (bot->isMoving())
        return IronAssemblyNatureTotemStep::None;

    Creature* totem = bot->GetMap()->GetCreature(bot->m_SummonSlot[SUMMON_SLOT_TOTEM_AIR]);
    bool const placed = totem && totem->GetUInt32Value(UNIT_CREATED_BY_SPELL) == spellId &&
                        totem->GetDistance(bot) <= ULDUAR_IRON_ASSEMBLY_NATURE_TOTEM_REDROP;
    return placed ? IronAssemblyNatureTotemStep::None : IronAssemblyNatureTotemStep::Drop;
}
}
