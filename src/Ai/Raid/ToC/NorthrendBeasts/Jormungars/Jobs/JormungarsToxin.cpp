/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JormungarsToxin.h"

#include <algorithm>
#include <vector>

#include "Group.h"
#include "JormungarsState.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCEncounterGate.h"

namespace ToCNorthrendBeasts
{
namespace
{
bool HasPlayer(std::vector<Player*> const& players, ObjectGuid const& guid)
{
    return std::any_of(players.begin(), players.end(), [&guid](Player* player) { return player->GetGUID() == guid; });
}
}

void RefreshToxinHeals(PlayerbotAI* botAI, ToxinHealState& state)
{
    Player* bot = botAI->GetBot();
    uint32 const now = getMSTime();
    if (state.memoValid && state.memoMs == now)
        return;

    state.memoMs = now;
    state.memoValid = true;
    state.open = ToCEncounterGateOpen(botAI, ToCEncounter::NorthrendBeasts);

    std::vector<Player*> carriers;
    std::vector<Player*> healers;
    bool bile = false;
    Group* group = bot->GetGroup();
    if (group && state.open)
    {
        uint32 const toxinId = sSpellMgr->GetSpellIdForDifficulty(SPELL_PARALYTIC_TOXIN, bot);
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (!member || !member->IsInWorld() || !member->IsAlive() ||
                member->GetMapId() != TRIAL_OF_THE_CRUSADER_MAP_ID || member->GetInstanceId() != bot->GetInstanceId())
                continue;

            bile = bile || member->HasAura(SPELL_BURNING_BILE);
            if (member->HasAura(toxinId))
                carriers.push_back(member);
            else if (PlayerbotAI::IsHeal(member) && GET_PLAYERBOT_AI(member))
                healers.push_back(member);
        }
    }

    JormungarsState const* worms = JormungarsStateOf(bot);
    state.cureRuns = bile && worms && worms->engaged;
    if (state.cureRuns)
        carriers.clear();

    std::vector<ObjectGuid> ended;
    for (auto const& duty : state.carrierOf)
        if (!HasPlayer(healers, duty.first) || !HasPlayer(carriers, duty.second))
            ended.push_back(duty.first);

    for (ObjectGuid const& healer : ended)
        state.carrierOf.erase(healer);

    std::sort(carriers.begin(), carriers.end(),
              [](Player* lhs, Player* rhs) { return lhs->GetGUID() < rhs->GetGUID(); });
    for (Player* carrier : carriers)
    {
        ObjectGuid const carrierGuid = carrier->GetGUID();
        if (std::any_of(state.carrierOf.begin(), state.carrierOf.end(),
                        [&carrierGuid](auto const& duty) { return duty.second == carrierGuid; }))
            continue;

        Player* nearest = nullptr;
        float nearestDist = 0.0f;
        for (Player* healer : healers)
        {
            if (state.carrierOf.count(healer->GetGUID()))
                continue;

            float const dist = healer->GetExactDist(carrier);
            if (!nearest || dist < nearestDist || (!(nearestDist < dist) && healer->GetGUID() < nearest->GetGUID()))
            {
                nearest = healer;
                nearestDist = dist;
            }
        }

        if (nearest)
            state.carrierOf[nearest->GetGUID()] = carrierGuid;
    }
}

Player* GetWormToxinHealTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    ToxinHealState const* state = bot && bot->IsAlive() ? ToxinHealsOf(bot) : nullptr;
    if (!state)
        return nullptr;

    auto const duty = state->carrierOf.find(bot->GetGUID());
    return duty != state->carrierOf.end() ? ObjectAccessor::GetPlayer(*bot, duty->second) : nullptr;
}

char const* GetWormToxinSelfPurge(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive() || IsBeastsTank(bot))
        return nullptr;

    ToxinHealState const* state = ToxinHealsOf(bot);
    if (!state || !state->open || state->cureRuns)
        return nullptr;

    Aura* toxin = bot->GetAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_PARALYTIC_TOXIN, bot));
    AuraEffect* slow = toxin ? toxin->GetEffect(EFFECT_0) : nullptr;
    if (!slow || slow->GetAmount() > WORM_TOXIN_STUCK_SLOW)
        return nullptr;

    switch (bot->getClass())
    {
        case CLASS_PALADIN:
            return "divine shield";
        case CLASS_MAGE:
            return "ice block";
        default:
            return nullptr;
    }
}
}
