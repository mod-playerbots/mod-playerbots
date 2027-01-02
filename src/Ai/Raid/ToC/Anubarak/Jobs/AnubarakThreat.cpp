/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakThreat.h"

#include <algorithm>
#include <unordered_map>
#include <utility>
#include <vector>

#include "AnubarakBurrowers.h"
#include "AnubarakCommon.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "RaidRedirectThreat.h"
#include "Timer.h"
#include "ToCData.h"
#include "ToCSharedHelpers.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr uint32 ANUBARAK_REDIRECT_PULL_MS = 10000;
constexpr float ANUBARAK_TRICKS_RANGE = 20.0f;
}

void UpdateThreatCap(Player* bot, AnubarakState* state)
{
    if (!IsToCDpsBot(bot))
        return;

    if (state->phaseValue != AnubarakPhase::Surface && state->phaseValue != AnubarakPhase::Swarm)
        return;

    ThreatCapLatch& cap = state->mine[bot->GetGUID()].threatCap;
    uint32 const now = getMSTime();
    if (cap.memoValid && cap.memoMs == now)
        return;

    cap.memoValid = true;
    cap.memoMs = now;
    cap.value = false;

    Creature* boss = GetAnubarak(bot);
    Unit* victim = boss ? boss->GetVictim() : nullptr;
    Player* tank = victim ? victim->ToPlayer() : nullptr;
    if (!tank || tank == bot || !IsAnubarakTankPlayer(tank))
        return;

    float const own = boss->GetThreatMgr().GetThreat(bot);
    float const held = boss->GetThreatMgr().GetThreat(tank);
    if (!cap.capped && own > 0.0f && own >= ANUBARAK_THREAT_CAP * held)
        cap.capped = true;
    else if (cap.capped && own < ANUBARAK_THREAT_RELEASE * held)
        cap.capped = false;

    cap.value = cap.capped;
}

bool AnubarakThreatCapped(Player* bot)
{
    if (!IsToCDpsBot(bot))
        return false;

    AnubarakState const* state = StateOf(GET_PLAYERBOT_AI(bot));
    if (!state || (state->phaseValue != AnubarakPhase::Surface && state->phaseValue != AnubarakPhase::Swarm))
        return false;

    AnubarakMine const* mine = MineOf(bot);
    return mine && mine->threatCap.value;
}

bool AnubarakBurrowerThreatCapped(Player* bot, Unit* burrower)
{
    if (!IsToCDpsBot(bot) || !burrower || burrower->GetEntry() != static_cast<uint32>(ToCNpcs::NPC_NERUBIAN_BURROWER))
        return false;

    AnubarakMine* mine = StateOf(GET_PLAYERBOT_AI(bot)) ? Mine(bot) : nullptr;
    Unit* victim = mine ? burrower->GetVictim() : nullptr;
    Player* tank = victim ? victim->ToPlayer() : nullptr;
    if (!tank || tank == bot || !IsAnubarakTankPlayer(tank))
        return false;

    float const own = burrower->GetThreatMgr().GetThreat(bot);
    float const held = burrower->GetThreatMgr().GetThreat(tank);
    bool& capped = mine->burrowerCaps[burrower->GetGUID()];
    if (!capped && own > 0.0f && own >= ANUBARAK_THREAT_CAP * held)
        capped = true;
    else if (capped && own < ANUBARAK_THREAT_RELEASE * held)
        capped = false;

    return capped;
}

bool AnubarakBurrowerAreaCapped(Player* bot, Unit* burrower)
{
    if (!IsToCDpsBot(bot) || !PlayerbotAI::IsMelee(bot) || !burrower ||
        burrower->GetEntry() != static_cast<uint32>(ToCNpcs::NPC_NERUBIAN_BURROWER))
        return false;

    AnubarakMine* mine = StateOf(GET_PLAYERBOT_AI(bot)) ? Mine(bot) : nullptr;
    Unit* victim = mine ? burrower->GetVictim() : nullptr;
    Player* tank = victim ? victim->ToPlayer() : nullptr;
    if (!tank || tank == bot || !IsAnubarakTankPlayer(tank))
        return false;

    float const own = burrower->GetThreatMgr().GetThreat(bot);
    float const held = burrower->GetThreatMgr().GetThreat(tank);
    bool& capped = mine->burrowerAreaCaps[burrower->GetGUID()];
    if (!capped && own > 0.0f && own >= ANUBARAK_MELEE_AREA_CAP * held)
        capped = true;
    else if (capped && own < ANUBARAK_MELEE_AREA_RELEASE * held)
        capped = false;

    return capped;
}

bool AnubarakBurrowerAreaCappedNear(Player* bot, Position const& at, float range)
{
    AnubarakState const* state = bot ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state)
        return false;

    for (Creature* burrower : ResolveAlive(bot, state->burrowers))
        if (!burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) &&
            Dist2d(burrower->GetPosition(), at) <= range + burrower->GetCombatReach() &&
            AnubarakBurrowerAreaCapped(bot, burrower))
            return true;

    return false;
}

char const* GetAnubarakCleaveBuffToDrop(PlayerbotAI* botAI)
{
    static char const* const buffs[] = {"blade flurry", "sweeping strikes"};
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !IsToCDpsBot(bot) || !PlayerbotAI::IsMelee(bot) || !AnubarakEngaged(botAI))
        return nullptr;

    for (char const* buff : buffs)
        if (botAI->HasAura(buff, bot) &&
            AnubarakBurrowerAreaCappedNear(bot, bot->GetPosition(), NOMINAL_MELEE_RANGE + bot->GetCombatReach()))
            return buff;

    return nullptr;
}

bool AnubarakBurrowerThreatCappedNear(Player* bot, Position const& at, float range)
{
    AnubarakState const* state = bot ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state)
        return false;

    for (Creature* burrower : ResolveAlive(bot, state->burrowers))
        if (!burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) && Dist2d(burrower->GetPosition(), at) <= range &&
            AnubarakBurrowerThreatCapped(bot, burrower))
            return true;

    return false;
}

bool GetAnubarakRedirect(Player* bot, AnubarakRedirect& out)
{
    out = AnubarakRedirect();
    uint8 const cls = bot ? bot->getClass() : 0;
    PlayerbotAI* botAI = cls == CLASS_HUNTER || cls == CLASS_ROGUE ? GET_PLAYERBOT_AI(bot) : nullptr;
    AnubarakState const* state = botAI ? StateOf(botAI) : nullptr;
    if (!state || !bot->IsAlive() || bot->HasAura(SPELL_MARK))
        return false;

    thread_local ToCGroupMemo<RedirectRoster> redirectMemo;
    RedirectRoster const roster = redirectMemo.Get(bot, [bot](RedirectRoster& found)
    {
        ForEachGroupMember(bot, [&](Player* member)
        {
            if (!member->IsAlive() || !GET_PLAYERBOT_AI(member))
                return false;

            if (member->getClass() == CLASS_HUNTER)
                found.hunters.push_back(member->GetGUID());
            else if (member->getClass() == CLASS_ROGUE && found.firstRogue.IsEmpty())
                found.firstRogue = member->GetGUID();

            return false;
        });
    });

    ObjectGuid const firstHunter = roster.hunters.empty() ? ObjectGuid::Empty : roster.hunters.front();
    bool const pull = getMSTimeDiff(state->pullMs, getMSTime()) < ANUBARAK_REDIRECT_PULL_MS;
    if (pull && (bot->GetGUID() == firstHunter || bot->GetGUID() == roster.firstRogue))
    {
        Player* tank = state->mainTank.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, state->mainTank);
        if (!tank || !tank->IsAlive() || tank == bot)
            return false;

        out.tank = tank;
        out.dump = GetAnubarak(bot);
        return true;
    }

    std::vector<std::pair<Creature*, Player*>> loose;
    std::unordered_map<ObjectGuid, uint8> const& owners = BurrowerOwners(bot, *state);
    for (Creature* burrower : ResolveAlive(bot, state->burrowers))
    {
        auto const owner = owners.find(burrower->GetGUID());
        if (burrower->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || owner == owners.end())
            continue;

        Player* tank = UsableSideTank(bot, *state, owner->second);
        if (tank && GET_PLAYERBOT_AI(tank) && burrower->GetVictim() != tank)
            loose.emplace_back(burrower, tank);
    }

    std::sort(loose.begin(), loose.end(),
              [](auto const& a, auto const& b) { return a.first->GetGUID() < b.first->GetGUID(); });

    if (cls == CLASS_ROGUE)
    {
        Unit* current = botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        for (auto const& [burrower, tank] : loose)
        {
            if (burrower != current || !bot->IsWithinDistInMap(tank, ANUBARAK_TRICKS_RANGE))
                continue;

            out.tank = tank;
            out.dump = burrower;
            return true;
        }

        return false;
    }

    size_t index = 0;
    for (ObjectGuid const& hunter : roster.hunters)
    {
        if (hunter == bot->GetGUID())
            break;

        if (!(pull && hunter == firstHunter))
            ++index;
    }

    if (index >= loose.size())
        return false;

    out.tank = loose[index].second;
    out.dump = loose[index].first;
    return true;
}

bool AnubarakRedirectDue(PlayerbotAI* botAI, Player* bot)
{
    AnubarakRedirect redirect;
    if (!AnubarakEngaged(botAI) || !GetAnubarakRedirect(bot, redirect) || !redirect.tank)
        return false;

    if (bot->getClass() == CLASS_ROGUE)
        return botAI->CanCastSpell("tricks of the trade", redirect.tank);

    return botAI->CanCastSpell("misdirection", redirect.tank) ||
           (redirect.dump && EncounterHelpers::IsMisdirectionActive(bot));
}
}
