/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Healing.h"

#include <algorithm>
#include <limits>
#include <string>
#include <vector>

#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Timer.h"
#include "XT002State.h"
#include "XT002Tanks.h"

namespace UldXT002
{
namespace
{
Player* FindLivingMember(Group* group, ObjectGuid const& guid)
{
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->GetGUID() == guid)
            return member->IsAlive() ? member : nullptr;
    }

    return nullptr;
}

Player* FindByGuid(std::vector<Player*> const& players, ObjectGuid const& guid)
{
    auto const it = std::find_if(players.begin(), players.end(),
                                 [&guid](Player* player) { return player->GetGUID() == guid; });
    return it != players.end() ? *it : nullptr;
}

bool CanGoToXT002BombCarrier(Player* healer)
{
    return GET_PLAYERBOT_AI(healer) && !healer->HasAura(GetXT002GravityBombSpellId(healer)) &&
           !healer->HasAura(GetXT002SearingLightSpellId(healer));
}

bool HealsItselfUnderXT002Bomb(Player* carrier) { return GET_PLAYERBOT_AI(carrier) && PlayerbotAI::IsHeal(carrier); }

Player* NearestFreeXT002BombHealer(XT002BombHealState const& state, std::vector<Player*> const& healers,
                                   Player* carrier, float maxDistance)
{
    Player* nearest = nullptr;
    float nearestDistance = 0.0f;
    for (Player* healer : healers)
    {
        if (!CanGoToXT002BombCarrier(healer))
            continue;

        bool const latchedElsewhere =
            std::any_of(state.healers.begin(), state.healers.end(),
                        [healer](auto const& latch) { return latch.second == healer->GetGUID(); });
        if (latchedElsewhere)
            continue;

        float const distance = healer->GetExactDist2d(carrier);
        if (distance > maxDistance)
            continue;

        if (!nearest || distance < nearestDistance)
        {
            nearest = healer;
            nearestDistance = distance;
        }
    }

    return nearest;
}
}

void ElectXT002BuffTank(XT002BuffTankState& state, Player* bot, Unit* xt002)
{
    Group* group = bot->GetGroup();
    if (!group || !xt002 || !xt002->IsInCombat() || !bot->GetInstanceId())
        return;

    Player* holder = GetXT002TankRoles(bot, xt002).holder;
    if (!holder)
        return;

    uint32 const now = getMSTime();

    if (!state.lastAskedMs || getMSTimeDiff(state.lastAskedMs, now) > ULDUAR_XT002_BUFF_TANK_STALE_MS)
    {
        state.tank = holder->GetGUID();
        state.candidate.Clear();
    }
    state.lastAskedMs = now;

    if (holder->GetGUID() == state.tank)
        state.candidate.Clear();
    else
    {
        if (holder->GetGUID() != state.candidate)
        {
            state.candidate = holder->GetGUID();
            state.candidateSinceMs = now;
        }

        if (!FindLivingMember(group, state.tank) ||
            getMSTimeDiff(state.candidateSinceMs, now) >= ULDUAR_XT002_BUFF_TANK_SETTLE_MS)
        {
            state.tank = holder->GetGUID();
            state.candidate.Clear();
        }
    }
}

Player* GetXT002BuffTank(Player* bot, Unit* xt002)
{
    Group* group = bot->GetGroup();
    if (!group || !xt002 || !xt002->IsInCombat() || !bot->GetInstanceId())
        return nullptr;

    XT002State const* state = XT002StateOf(bot);
    if (!state)
        return nullptr;

    return FindLivingMember(group, state->buffTank.tank);
}

Player* GetXT002BuffTarget(PlayerbotAI* botAI, std::string const& spell)
{
    Player* tank = GetXT002BuffTank(botAI->GetBot(), GetXT002(botAI));
    if (!tank)
        return nullptr;

    bool const ownOnly = spell == "beacon of light" || spell == "renew";
    if (botAI->HasAura(spell, tank, false, ownOnly))
        return nullptr;

    if (spell == "power word: shield" && botAI->HasAura("weakened soul", tank))
        return nullptr;

    return botAI->CanCastSpell(spell, tank) ? tank : nullptr;
}

std::vector<Player*> GetXT002BombCarriers(Player* bot)
{
    std::vector<Player*> carriers;
    Group* group = bot->GetGroup();
    if (!group)
        return carriers;

    uint32 const bomb = GetXT002GravityBombSpellId(bot);
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->GetMapId() == bot->GetMapId() && member->HasAura(bomb))
            carriers.push_back(member);
    }

    return carriers;
}

void UpdateXT002BombHeals(XT002BombHealState& state, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group || !bot->GetInstanceId() || !PlayerbotAI::IsHeal(bot))
        return;

    std::vector<Player*> const carriers = GetXT002BombCarriers(bot);
    if (carriers.empty() && state.healers.empty())
        return;

    std::vector<Player*> healers;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (member && member->IsAlive() && member->GetMapId() == bot->GetMapId() && PlayerbotAI::IsHeal(member))
            healers.push_back(member);
    }

    float const healRange = sPlayerbotAIConfig.HealDistance;
    auto const covered = [&healers, healRange](Player* carrier)
    {
        return std::any_of(healers.begin(), healers.end(), [carrier, healRange](Player* healer)
                           { return healer->GetExactDist2d(carrier) <= healRange; });
    };

    std::vector<ObjectGuid> released;
    std::vector<ObjectGuid> outOfReach;
    for (auto const& [carrierGuid, healerGuid] : state.healers)
    {
        Player* carrier = FindByGuid(carriers, carrierGuid);
        Player* healer = FindByGuid(healers, healerGuid);
        if (!carrier || !healer || !CanGoToXT002BombCarrier(healer))
            released.push_back(carrierGuid);
        else if (state.inReach.count(carrierGuid) && healer->GetExactDist2d(carrier) > healRange)
            (covered(carrier) ? released : outOfReach).push_back(carrierGuid);
    }

    for (ObjectGuid const& carrier : released)
    {
        state.healers.erase(carrier);
        state.inReach.erase(carrier);
    }

    for (ObjectGuid const& carrier : outOfReach)
        state.inReach.erase(carrier);

    for (Player* carrier : carriers)
    {
        ObjectGuid const carrierGuid = carrier->GetGUID();
        if (state.healers.count(carrierGuid) || HealsItselfUnderXT002Bomb(carrier))
            continue;

        if (!covered(carrier))
        {
            if (Player* nearest =
                    NearestFreeXT002BombHealer(state, healers, carrier, std::numeric_limits<float>::max()))
                state.healers[carrierGuid] = nearest->GetGUID();
        }
        else if (carrier->GetHealthPct() <= ULDUAR_XT002_BOMB_HEAL_TOP_PCT)
        {
            if (Player* nearest = NearestFreeXT002BombHealer(state, healers, carrier, healRange))
            {
                state.inReach.insert(carrierGuid);
                state.healers[carrierGuid] = nearest->GetGUID();
            }
        }
    }
}

XT002BombHealLatch GetXT002BombHealLatch(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group || !bot->GetInstanceId() || !PlayerbotAI::IsHeal(bot))
        return {};

    XT002State const* state = XT002StateOf(bot);
    if (!state || state->bombHeal.healers.empty())
        return {};

    std::vector<Player*> const carriers = GetXT002BombCarriers(bot);
    for (auto const& [carrier, healer] : state->bombHeal.healers)
        if (healer == bot->GetGUID())
            return {FindByGuid(carriers, carrier), state->bombHeal.inReach.count(carrier) == 0};

    return {};
}

Player* GetXT002BombHealTarget(Player* bot)
{
    if (bot->HasAura(GetXT002GravityBombSpellId(bot)))
        return PlayerbotAI::IsHeal(bot) && bot->GetHealthPct() <= ULDUAR_XT002_BOMB_HEAL_TOP_PCT ? bot : nullptr;

    Player* carrier = GetXT002BombHealLatch(bot).carrier;
    if (!carrier || carrier->GetHealthPct() > ULDUAR_XT002_BOMB_HEAL_TOP_PCT)
        return nullptr;

    return bot->GetExactDist2d(carrier) <= sPlayerbotAIConfig.HealDistance ? carrier : nullptr;
}

bool IsXT002HolderBuffDue(PlayerbotAI* botAI, Player* bot, uint8 classId, std::string const& spell,
                          char const* strategy)
{
    if (bot->getClass() != classId || !PlayerbotAI::IsHeal(bot))
        return false;

    if (strategy && !botAI->HasStrategy(strategy, BOT_STATE_COMBAT))
        return false;

    return GetXT002BuffTarget(botAI, spell) != nullptr;
}

bool IsXT002BombHealWalkDue(Player* bot)
{
    if (!PlayerbotAI::IsHeal(bot))
        return false;

    XT002BombHealLatch const latch = GetXT002BombHealLatch(bot);
    return latch.carrier && latch.sent && bot->GetExactDist2d(latch.carrier) > sPlayerbotAIConfig.HealDistance;
}

bool IsXT002BombCarrierHealDue(Player* bot)
{
    return PlayerbotAI::IsHeal(bot) && GetXT002BombHealTarget(bot) != nullptr;
}
}
