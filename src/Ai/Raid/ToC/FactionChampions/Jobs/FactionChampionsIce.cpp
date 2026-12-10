/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsIce.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "Creature.h"
#include "FactionChampionsChain.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellAuras.h"
#include "ToCEncounterGate.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr KillOrderRow ICE_ORDER[] = {
    {ToCFactionChampions::NPC_ALLIANCE_PALADIN_RETRIBUTION, ToCFactionChampions::NPC_HORDE_PALADIN_RETRIBUTION},
    {ToCFactionChampions::NPC_ALLIANCE_SHAMAN_ENHANCEMENT, ToCFactionChampions::NPC_HORDE_SHAMAN_ENHANCEMENT},
    {ToCFactionChampions::NPC_ALLIANCE_ROGUE, ToCFactionChampions::NPC_HORDE_ROGUE},
    {ToCFactionChampions::NPC_ALLIANCE_DEATH_KNIGHT, ToCFactionChampions::NPC_HORDE_DEATH_KNIGHT},
    {ToCFactionChampions::NPC_ALLIANCE_WARRIOR, ToCFactionChampions::NPC_HORDE_WARRIOR},
};

bool IsEntryOf(KillOrderRow const& row, uint32 entry)
{
    return entry == static_cast<uint32>(row.alliance) || entry == static_cast<uint32>(row.horde);
}

bool KeepsIceDuty(Player* member)
{
    if (member->getClass() != CLASS_DEATH_KNIGHT || !member->HasSpell(SPELL_CHAINS_OF_ICE))
        return false;

    PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
    return memberAI && !FactionChampionsChainLink(memberAI);
}
}

void UpdateIce(FactionChampionsState& state, std::vector<Player*> const& members)
{
    ObjectGuid const kill = state.killTarget;
    auto const memberOf = [&members](ObjectGuid guid) -> Player*
    {
        auto const found = std::find_if(members.begin(), members.end(),
                                        [guid](Player* member) { return member->GetGUID() == guid; });
        return found != members.end() ? *found : nullptr;
    };

    auto const taken = [&state](ObjectGuid guid)
    {
        return std::any_of(state.ice.begin(), state.ice.end(),
                           [guid](auto const& duty) { return duty.second == guid; });
    };

    auto const free = [&](Champion const& champion)
    {
        return champion.inCombat && champion.guid != kill && IsFactionChampionMelee(champion.entry) &&
               !taken(champion.guid);
    };

    std::vector<ObjectGuid> released;
    for (auto const& [dk, guid] : state.ice)
    {
        Player* member = memberOf(dk);
        PlayerbotAI* memberAI = member ? GET_PLAYERBOT_AI(member) : nullptr;
        auto const champion = std::find_if(state.champions.begin(), state.champions.end(),
                                           [guid = guid](Champion const& alive) { return alive.guid == guid; });
        if (!memberAI || FactionChampionsChainLink(memberAI) || champion == state.champions.end() ||
            !champion->inCombat || (guid == kill && std::any_of(state.champions.begin(), state.champions.end(), free)))
            released.push_back(dk);
    }

    for (ObjectGuid const& dk : released)
        state.ice.erase(dk);

    auto const deal = [&](Champion const& champion)
    {
        Player* best = nullptr;
        float bestDist = 0.0f;
        for (Player* member : members)
        {
            if (state.ice.count(member->GetGUID()) || member->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
                !KeepsIceDuty(member))
                continue;

            float const dist = Dist2d(member->GetPositionX(), member->GetPositionY(), champion.x, champion.y);
            if (!best || dist < bestDist)
            {
                best = member;
                bestDist = dist;
            }
        }

        if (best)
            state.ice[best->GetGUID()] = champion.guid;
    };

    for (KillOrderRow const& row : ICE_ORDER)
        for (Champion const& champion : state.champions)
            if (IsEntryOf(row, champion.entry) && free(champion))
                deal(champion);

    for (Champion const& champion : state.champions)
        if (champion.guid == kill && champion.inCombat && IsFactionChampionMelee(champion.entry) &&
            !taken(champion.guid))
            deal(champion);
}

ObjectGuid FactionChampionsIceDutyOf(Player* member)
{
    FactionChampionsState const* state = member ? ChampionsOf(member) : nullptr;
    if (!state || !state->live)
        return ObjectGuid::Empty;

    auto const duty = state->ice.find(member->GetGUID());
    return duty != state->ice.end() ? duty->second : ObjectGuid::Empty;
}

Unit* FactionChampionsIceTarget(PlayerbotAI* botAI)
{
    if (!botAI || !ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    if (!state || !state->live)
        return nullptr;

    Player* bot = botAI->GetBot();
    auto const duty = state->ice.find(bot->GetGUID());
    return duty != state->ice.end() ? AliveCreature(bot, duty->second) : nullptr;
}

bool FactionChampionsHasIceDuty(PlayerbotAI* botAI) { return FactionChampionsIceTarget(botAI) != nullptr; }
}
