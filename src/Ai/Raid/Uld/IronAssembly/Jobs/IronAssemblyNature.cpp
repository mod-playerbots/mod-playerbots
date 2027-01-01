/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyNature.h"
#include "Creature.h"
#include "IronAssemblyState.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "TotemsShamanStrategy.h"
#include "UldEncounterGate.h"
#include <algorithm>
#include <string>
#include <tuple>

namespace UldIronAssembly
{
namespace
{
struct Shaman
{
    Player* player = nullptr;
    std::string air;

    auto Rank() const
    {
        return std::tuple(air != "nature resistance", !PlayerbotAI::IsRanged(player), player->GetGUID());
    }
};

uint32 NatureTotemSpell(Player* bot)
{
    auto const known =
        std::ranges::find_if(NATURE_RESISTANCE_TOTEM, [bot](uint32 spellId) { return bot->HasSpell(spellId); });
    return known != std::end(NATURE_RESISTANCE_TOTEM) ? *known : 0;
}

std::string AirTotemOf(PlayerbotAI* botAI)
{
    for (char const* strategy : {"nature resistance", "wrath of air", "windfury", "grounding"})
        if (botAI->HasStrategy(strategy, BOT_STATE_COMBAT))
            return strategy;

    return "";
}

ObjectGuid PickShaman(Player* bot)
{
    std::vector<Shaman> shamans;
    for (Player* member : Raid(bot))
        if (member->getClass() == CLASS_SHAMAN && AiOf(member) && NatureTotemSpell(member))
            shamans.push_back({member, AirTotemOf(AiOf(member))});

    Shaman const* best = nullptr;
    for (Shaman const& shaman : shamans)
    {
        bool const spare = shaman.air.empty() || shaman.air == "nature resistance" ||
                           std::ranges::count(shamans, shaman.air, &Shaman::air) > 1;
        if (spare && (!best || shaman.Rank() < best->Rank()))
            best = &shaman;
    }

    return best ? best->player->GetGUID() : ObjectGuid::Empty;
}

Player* HeldShaman(IronAssemblyEncounterState const& state, Player* bot)
{
    Player* holder = ObjectAccessor::FindPlayer(state.natureTotemShaman);
    return holder && holder->GetGroup() == bot->GetGroup() && holder->IsAlive() && holder->IsInMap(bot) ? holder
                                                                                                       : nullptr;
}

bool ButtonSet(Player* bot, uint32 totem)
{
    ActionButton const* button = bot->GetActionButton(TOTEM_BAR_SLOT_AIR);
    return button && button->GetType() == ACTION_BUTTON_SPELL && button->GetAction() == totem;
}
}

uint8 ResistWantedSchools(PlayerbotAI* botAI, uint8 /*previous*/)
{
    return BossStateGateLive(botAI, ULD_BOSS_ASSEMBLY) ? RAID_RESIST_NATURE : 0;
}

bool NatureHunter(PlayerbotAI* botAI)
{
    return botAI && IsRaidResistHunterHolding(botAI, ULD_IRON_ASSEMBLY_RESIST_AURA);
}

void ElectNatureTotem(IronAssemblyEncounterState& state, Player* bot)
{
    if (HeldShaman(state, bot) || state.natureTotemElectTick == WorldTick())
        return;

    state.natureTotemElectTick = WorldTick();
    state.natureTotemShaman = PickShaman(bot);
}

Player* NatureTotemShaman(Player* bot)
{
    IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot);
    return state ? HeldShaman(*state, bot) : nullptr;
}

bool HoldsNatureTotem(Player* bot)
{
    return bot->getClass() == CLASS_SHAMAN && ViewOf(bot).active && NatureTotemShaman(bot) == bot;
}

bool NatureTotemDue(Player* bot)
{
    uint32 const spellId = HoldsNatureTotem(bot) ? NatureTotemSpell(bot) : 0;
    if (!spellId || !ButtonSet(bot, spellId))
        return spellId;

    Creature* totem = bot->GetMap()->GetCreature(bot->m_SummonSlot[SUMMON_SLOT_TOTEM_AIR]);
    return !bot->isMoving() && (!totem || totem->GetUInt32Value(UNIT_CREATED_BY_SPELL) != spellId ||
                                totem->GetDistance(bot) > ULDUAR_IRON_ASSEMBLY_NATURE_TOTEM_REDROP);
}

bool RaiseNatureTotem(Player* bot)
{
    if (!NatureTotemDue(bot))
        return false;

    PlayerbotAI* botAI = AiOf(bot);
    uint32 const spellId = NatureTotemSpell(bot);
    return ButtonSet(bot, spellId) ? botAI->CastSpell(spellId, bot)
                                   : botAI->DoSpecificAction("set nature resistance totem", Event(), true);
}
}
