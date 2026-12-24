/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsBallOpener.h"

#include <vector>

#include "FactionChampionsBallCommon.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsDefenceGrip.h"
#include "FactionChampionsTargets.h"
#include "Map.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr uint32 OPENER_MIN_CHAMPIONS = 3;
constexpr float OPENER_MARGIN = 1.0f;

constexpr std::array<OpenerSpell, 5> OPENER_SPELLS = {INTIMIDATING_SHOUT, PSYCHIC_SCREAM, HUNGERING_COLD,
                                                      HOWL_OF_TERROR, FROST_NOVA};

bool IsGripDk(Player* player)
{
    PlayerbotAI* memberAI = GET_PLAYERBOT_AI(player);
    Position stand;
    return memberAI && FactionChampionsGripTarget(memberAI, stand) != nullptr;
}

size_t CollectTrinketsInReach(PlayerbotAI* botAI, Player* caster, SpellInfo const* info,
                              std::vector<Unit*> const& champions, std::vector<Unit*>* inReach)
{
    size_t count = 0;
    float const radius = SpellRadius(info, caster);
    for (Unit* champion : champions)
    {
        float const distance = caster->GetExactDist2d(champion);
        if (distance <= radius + OPENER_MARGIN && FactionChampionsGripGuarded(botAI, champion))
        {
            if (inReach)
                inReach->clear();

            return 0;
        }

        if (distance <= radius - OPENER_MARGIN && FactionChampionsTrinketReady(champion) &&
            !champion->IsImmunedToSpell(info))
        {
            ++count;
            if (inReach)
                inReach->push_back(champion);
        }
    }

    return count;
}

std::vector<Unit*> TrinketsInReach(PlayerbotAI* botAI, Player* caster, SpellInfo const* info,
                                   std::vector<Unit*> const& champions)
{
    std::vector<Unit*> inReach;
    CollectTrinketsInReach(botAI, caster, info, champions, &inReach);
    return inReach;
}
}

void UpdateOpener(BallState& state, PlayerbotAI* botAI, std::vector<Player*> const& members)
{
    Map* map = botAI->GetBot()->FindMap();
    std::vector<Unit*> champions;
    if (map && map->IsHeroic())
        champions = FactionChampionsInCombat(botAI);

    ObjectGuid const holding = state.opener.empty() ? ObjectGuid::Empty : state.opener.begin()->first;
    Player* best = nullptr;
    uint32 bestSpell = 0;
    size_t bestCount = 0;
    for (Player* member : members)
    {
        if (champions.size() < OPENER_MIN_CHAMPIONS || !GET_PLAYERBOT_AI(member) || PlayerbotAI::IsHeal(member) ||
            member->HasUnitState(UNIT_STATE_LOST_CONTROL) || member->HasUnitFlag(UNIT_FLAG_SILENCED) ||
            IsGripDk(member))
            continue;

        for (OpenerSpell const& spell : OPENER_SPELLS)
        {
            uint32 const rank = KnownOpenerRank(member, spell);
            SpellInfo const* info = ReadyInstant(member, rank);
            if (!info)
                continue;

            size_t const count = CollectTrinketsInReach(botAI, member, info, champions, nullptr);
            bool const better = count > bestCount || (count == bestCount && member->GetGUID() == holding);
            if (count >= OPENER_MIN_CHAMPIONS && better)
            {
                best = member;
                bestSpell = rank;
                bestCount = count;
            }
        }
    }

    if (!holding.IsEmpty() && (!best || best->GetGUID() != holding))
        state.opener.erase(holding);

    if (best)
        state.opener[best->GetGUID()] = bestSpell;
}

Unit* FactionChampionsOpener(PlayerbotAI* botAI, uint32& spellId)
{
    BallState const* state = BallOf(botAI);
    if (!state)
        return nullptr;

    Player* bot = botAI->GetBot();
    auto const held = state->opener.find(bot->GetGUID());
    SpellInfo const* info = held != state->opener.end() ? sSpellMgr->GetSpellInfo(held->second) : nullptr;
    if (!info)
        return nullptr;

    spellId = held->second;
    if (!info->NeedsExplicitUnitTarget())
        return bot;

    Unit* nearest = nullptr;
    for (Unit* champion : TrinketsInReach(botAI, bot, info, FactionChampionsInCombat(botAI)))
        if (!nearest || bot->GetExactDist2d(champion) < bot->GetExactDist2d(nearest))
            nearest = champion;

    return nearest;
}
}
