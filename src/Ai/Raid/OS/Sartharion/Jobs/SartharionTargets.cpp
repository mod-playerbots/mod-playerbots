/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "SartharionTargets.h"

#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "GroupReference.h"
#include "OSShared.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "RaidDirectTargeting.h"
#include "ObjectAccessor.h"
#include "SartharionDrakes.h"
#include "SartharionRealm.h"
#include "SartharionState.h"
#include "SartharionWindows.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "Timer.h"

#include <algorithm>
#include <list>
#include <vector>

namespace OsSartharion
{
namespace
{
std::vector<std::vector<uint32>> const REALM_PRIORITY = {
    {NpcId::AcolyteOfShadron},
    {NpcId::AcolyteOfVesperon},
    {NpcId::DiscipleOfShadron},
    {NpcId::DiscipleOfVesperon},
};

std::vector<std::vector<uint32>> const PLATFORM_PRIORITY = {
    {NpcId::Tenebron}, {NpcId::Shadron}, {NpcId::Vesperon}, {NpcId::LavaBlaze}, {NpcId::Sartharion},
};

constexpr float PLATFORM_ADD_RANGE = 30.0f;
constexpr float WHELP_SPLASH_REACH = 12.0f;

bool InTiers(std::vector<std::vector<uint32>> const& tiers, uint32 entry)
{
    return std::any_of(tiers.begin(), tiers.end(), [entry](std::vector<uint32> const& tier)
                       { return std::find(tier.begin(), tier.end(), entry) != tier.end(); });
}

int32 HunterIndex(Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return -1;

    int32 index = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || !member->IsAlive() || member->getClass() != CLASS_HUNTER || !IsOsDutyBot(member))
            continue;

        if (member == bot)
            return index;

        ++index;
    }
    return -1;
}

bool IsSartharionFightUnit(Unit* unit)
{
    if (!unit || !InsideRoom(unit))
        return false;

    return unit->GetEntry() == NpcId::TwilightWhelp || InTiers(REALM_PRIORITY, unit->GetEntry()) ||
           InTiers(PLATFORM_PRIORITY, unit->GetEntry());
}

Unit* FirstOfTiers(Player* bot, std::vector<std::vector<uint32>> const& tiers)
{
    for (std::vector<uint32> const& tier : tiers)
        if (Unit* target = FindUnitByEntries(bot, tier, ROOM_SEARCH_RADIUS))
            return target;

    return nullptr;
}

Unit* PlatformDealerAdd(Player* bot)
{
    if (!PlatformDealer(bot) || !OnThePlatform(bot) || !TwilightRealmWorthEntering(bot) ||
        SquadWaitsForTenebron(bot))
    {
        return nullptr;
    }

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, OFFTANK_PICKUP_ENTRIES, PLATFORM_ADD_RANGE);

    Creature* pick = nullptr;
    for (Creature* add : found)
    {
        if (!add || !add->IsAlive() || add->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || !InsideRoom(add) ||
            bot->GetExactDist2d(add) > PLATFORM_ADD_RANGE)
        {
            continue;
        }

        bool const blaze = add->GetEntry() == NpcId::LavaBlaze;
        bool const pickBlaze = pick && pick->GetEntry() == NpcId::LavaBlaze;
        if (!pick || (blaze != pickBlaze ? blaze : add->GetHealth() < pick->GetHealth()))
            pick = add;
    }
    return pick;
}

Unit* TargetWithDrakesGone(Player* bot)
{
    Unit* boss = DrakesGone(bot) ? GetSartharion(bot) : nullptr;
    if (!boss || !PlayerbotAI::IsRanged(bot))
        return boss;

    Unit* blaze = FindUnitByEntries(bot, {NpcId::LavaBlaze}, ROOM_SEARCH_RADIUS);
    return blaze && bot->IsWithinCombatRange(blaze, GET_PLAYERBOT_AI(bot)->GetRange("spell")) ? blaze : boss;
}

Unit* SearchPriorityTarget(Player* bot)
{
    if (Unit* realm = LoneOffTankRaid(bot) ? NearestDeathInRealm(bot) : FirstOfTiers(bot, REALM_PRIORITY))
        return realm;

    if (Unit* add = PlatformDealerAdd(bot))
        return add;

    Unit* target = TargetWithDrakesGone(bot);
    return target ? target : FirstOfTiers(bot, PLATFORM_PRIORITY);
}
}

Unit* GetSartharionTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !IsRaidDpsBot(bot) || (!SartharionEncounterActive(bot) && !HasTwilightShift(bot)))
        return nullptr;

    if (Unit* skull = GetRaidHumanSkull(botAI, &IsSartharionFightUnit))
        return skull;

    return PriorityTarget(bot);
}

bool SartharionTargetPicks(PlayerbotAI* botAI) { return GetSartharionTarget(botAI) != nullptr; }

Unit* PriorityTarget(Player* bot)
{
    thread_local ObjectGuid cachedFor;
    thread_local uint32 cachedAtMs = 0;
    thread_local ObjectGuid cachedPick;

    uint32 const now = getMSTime();
    Unit* target = nullptr;
    if (cachedAtMs == now && cachedAtMs && cachedFor == bot->GetGUID())
        target = cachedPick ? ObjectAccessor::GetUnit(*bot, cachedPick) : nullptr;
    else
    {
        target = SearchPriorityTarget(bot);
        cachedFor = bot->GetGUID();
        cachedAtMs = now;
        cachedPick = target ? target->GetGUID() : ObjectGuid::Empty;
    }

    return target;
}

bool WhelpSplashHeld(Player* bot)
{
    return LoneOffTankRaid(bot) && IsRaidDpsBot(bot) && PlayerbotAI::IsRanged(bot) && OnThePlatform(bot) &&
           (!TenebronGone(bot) || AcolyteUp(bot));
}

bool LooseWhelpNear(Player* bot, Unit* aimed)
{
    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NpcId::TwilightWhelp, ROOM_SEARCH_RADIUS);

    return std::any_of(found.begin(), found.end(),
                       [bot, aimed](Creature const* whelp)
                       {
                           if (!whelp->IsAlive() || whelp->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
                               return false;

                           Player* victim = whelp->GetVictim() ? whelp->GetVictim()->ToPlayer() : nullptr;
                           if (victim && PlayerbotAI::IsTank(victim))
                               return false;

                           return bot->GetExactDist2d(whelp) <= WHELP_SPLASH_REACH ||
                                  (aimed && aimed->GetExactDist2d(whelp) <= WHELP_SPLASH_REACH);
                       });
}

Unit* TranquilizeTargetFor(Player* bot)
{
    int32 const index = HunterIndex(bot);
    if (index < 0)
        return nullptr;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, NpcId::LavaBlaze, TRANQUILIZING_SHOT_RANGE);

    std::vector<Unit*> enraged;
    for (Creature* creature : found)
    {
        if (!creature || !creature->IsAlive() || creature->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) ||
            !InsideRoom(creature))
        {
            continue;
        }

        if (creature->HasAura(SpellId::MoltenFury))
            enraged.push_back(creature);
    }

    if (enraged.empty())
        return nullptr;

    std::sort(enraged.begin(), enraged.end(),
              [](Unit const* lhs, Unit const* rhs) { return lhs->GetGUID() < rhs->GetGUID(); });

    return enraged[index % enraged.size()];
}

Player* RedirectTarget(Player* bot)
{
    Player* mainTank = EncounterHelpers::GetGroupMainTank(bot);

    if (EncounterElapsedMs(bot) < PULL_WINDOW_MS)
        return mainTank;

    Player* offTank = GetOffTank(bot);
    if (!offTank)
        return mainTank;

    if (DrakesGone(bot))
        return BlazeTankFor(bot);

    if (!LandedDrakes(bot).empty() || FindUnitByEntries(bot, OFFTANK_PICKUP_ENTRIES, ROOM_SEARCH_RADIUS))
        return offTank;

    return mainTank;
}

Player* BlazeTankFor(Player* bot)
{
    Unit* shot = bot->GetVictim();
    if (!shot || shot->GetEntry() != NpcId::LavaBlaze || !shot->IsAlive())
        return nullptr;

    Player* holder = shot->GetVictim() ? shot->GetVictim()->ToPlayer() : nullptr;
    if (holder && holder != bot && PlayerbotAI::IsAssistTank(holder) && OnThePlatform(holder))
        return holder;

    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;

    Player* nearest = nullptr;
    float best = 0.0f;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!member || member == bot || !member->IsAlive() || !PlayerbotAI::IsAssistTank(member) ||
            member->GetMapId() != bot->GetMapId() || !OnThePlatform(member))
        {
            continue;
        }

        float const distance = member->GetExactDist2d(shot);
        if (!nearest || distance < best)
        {
            nearest = member;
            best = distance;
        }
    }
    return nearest;
}

Unit* RedirectDumpTarget(Player* bot)
{
    if (!DrakesGone(bot))
        return PriorityTarget(bot);

    Unit* shot = bot->GetVictim();
    return shot && shot->GetEntry() == NpcId::LavaBlaze ? shot : nullptr;
}

Player* RedirectTankFor(Player* bot)
{
    if (!bot || bot->getClass() != CLASS_ROGUE)
        return RedirectTarget(bot);

    Unit* victim = bot->GetVictim();
    if (!victim)
        return nullptr;

    if (IsDrakeEntry(victim->GetEntry()))
        return GetOffTank(bot);

    Unit* boss = GetSartharion(bot);
    return boss && victim == boss ? EncounterHelpers::GetGroupMainTank(bot) : nullptr;
}

void UpdateSartharionThreatBrake(SartharionEncounterState& state, Player* bot)
{
    bool const held = state.threatBrake.count(bot->GetGUID()) != 0;
    bool braked = false;
    Unit* boss = nullptr;
    if ((IsRaidDpsBot(bot) || PlayerbotAI::IsAssistTank(bot)) && OnThePlatform(bot))
    {
        boss = GetSartharion(bot);
        Player* tank = EncounterHelpers::GetGroupMainTank(bot);
        if (boss && boss->IsAlive() && tank && tank != bot && tank->IsAlive())
        {
            float const top = boss->GetThreatMgr().GetThreat(tank);
            float const own = boss->GetThreatMgr().GetThreat(bot);
            float const share = held ? SARTHARION_THREAT_RELEASE : SARTHARION_THREAT_CAP;
            braked = top > 0.0f && own > 0.0f && own >= share * top;
        }
    }

    if (braked && !held)
        state.threatBrake.insert(bot->GetGUID());
    else if (!braked && held)
        state.threatBrake.erase(bot->GetGUID());

    Spell* repeat = braked ? bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) : nullptr;
    if (repeat && repeat->m_targets.GetUnitTarget() == boss)
        bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
}

bool SartharionThreatBraked(Player* bot)
{
    SartharionEncounterState const* state = bot ? SartharionStateOf(bot) : nullptr;
    return state && state->threatBrake.count(bot->GetGUID()) != 0;
}
}
