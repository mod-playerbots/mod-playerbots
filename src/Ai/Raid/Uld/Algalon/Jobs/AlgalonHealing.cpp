/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonHealing.h"

#include <algorithm>
#include <cstring>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "AiFactory.h"
#include "AiObjectContext.h"
#include "AlgalonHide.h"
#include "AlgalonTanks.h"
#include "Creature.h"
#include "Group.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "SharedDefines.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

using namespace EncounterHelpers;

namespace UldAlgalon
{
namespace
{
uint8 TankHealerRank(Player* member)
{
    switch (member->getClass())
    {
        case CLASS_PALADIN:
            return 0;
        case CLASS_PRIEST:
            return AiFactory::GetPlayerSpecTab(member) == PRIEST_TAB_DISCIPLINE ? 1 : 4;
        case CLASS_DRUID:
            return 2;
        case CLASS_SHAMAN:
            return 3;
        default:
            return 5;
    }
}

bool BetterTankHealer(Player* a, Player* b)
{
    uint8 const aRank = TankHealerRank(a);
    uint8 const bRank = TankHealerRank(b);
    return aRank != bRank ? aRank < bRank : a->GetGUID() < b->GetGUID();
}

uint8 TankHealerSlots(Player* bot, Group* group, bool stars)
{
    uint8 healers = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (InFight(member) && PlayerbotAI::IsHeal(member))
            ++healers;
    }

    uint8 const wanted =
        bot->GetMap()->Is25ManRaid() ? ULDUAR_ALGALON_TANK_HEALERS_25 : ULDUAR_ALGALON_TANK_HEALERS_10;
    uint8 const allButOne = healers > 1 ? healers - 1 : 0;
    return std::min<uint8>(wanted, stars ? allButOne : std::max<uint8>(1, allButOne));
}

bool TankHealReachable(Player* bot, Player* target)
{
    return CanStayOut(target) && bot->GetDistance2d(target) <= sPlayerbotAIConfig.HealDistance &&
           bot->IsWithinLOSInMap(target);
}

uint32 CastTimeMs(PlayerbotAI* botAI, char const* spell)
{
    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info ? info->CalcCastTime(botAI->GetBot()) : 0;
}

bool HealerFirstOpen(Player* bot, AlgalonEncounterState const& state)
{
    return state.phase == AlgalonPhase::One && !state.healerFirst.IsEmpty() && !IsAlgalonPhased(bot);
}

uint32 ExplosionLine(Player* member)
{
    uint32 const blast =
        member->GetMap()->Is25ManRaid() ? ULDUAR_ALGALON_STAR_EXPLOSION_MAX_25 : ULDUAR_ALGALON_STAR_EXPLOSION_MAX_10;
    return std::min(blast, member->GetMaxHealth());
}

Player* HealerUnderLine(Player* bot, AlgalonEncounterState const& state, Group* group)
{
    if (!HealerFirstOpen(bot, state))
        return nullptr;

    Player* lowest = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!CanStayOut(member) || !PlayerbotAI::IsHeal(member) || member->HasSpiritOfRedemptionAura() ||
            member->GetHealth() >= ExplosionLine(member) || !TankHealReachable(bot, member))
            continue;

        if (!lowest || member->GetHealth() < lowest->GetHealth())
            lowest = member;
    }

    return lowest;
}

std::map<ObjectGuid, uint32> HealsInFlight(Player* bot, Group* group)
{
    std::map<ObjectGuid, uint32> heals;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!InFight(member) || member == bot)
            continue;

        Spell const* cast = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (cast && cast->getState() == SPELL_STATE_PREPARING && cast->GetSpellInfo()->HasEffect(SPELL_EFFECT_HEAL))
            heals[cast->m_targets.GetUnitTargetGUID()] += ULDUAR_ALGALON_HEAL_IN_FLIGHT;
    }

    return heals;
}

AlgalonHealPick RaidUnderLine(Player* bot, AlgalonEncounterState const& state, Group* group)
{
    AlgalonHealPick pick;
    if (!HealerFirstOpen(bot, state))
        return pick;

    std::map<ObjectGuid, uint32> const inFlight = HealsInFlight(bot, group);
    std::vector<Player*> low;
    uint32 lowest = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!CanStayOut(member) || member->HasSpiritOfRedemptionAura())
            continue;

        auto const heal = inFlight.find(member->GetGUID());
        uint32 const health = member->GetHealth() + (heal != inFlight.end() ? heal->second : 0);
        if (health >= ExplosionLine(member))
            continue;

        low.push_back(member);
        bool const raid = !PlayerbotAI::IsHeal(member);
        if (pick.target && (raid != pick.raid ? raid : health >= lowest))
            continue;

        if (!TankHealReachable(bot, member))
            continue;

        pick.target = member;
        pick.raid = raid;
        lowest = health;
    }

    if (!pick.target)
        return pick;

    pick.critical = true;
    auto const splashed = [&pick](Player* member)
    { return pick.target->GetExactDist2d(member) <= ULDUAR_ALGALON_HEAL_SPLASH_RADIUS; };
    pick.splash = pick.raid && std::count_if(low.begin(), low.end(), splashed) >= ULDUAR_ALGALON_HEAL_SPLASH_MIN;
    return pick;
}
}

void EnsureTankHealers(Player* bot, Creature* boss, AlgalonEncounterState& state)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    uint8 const slots = TankHealerSlots(bot, group, state.phase != AlgalonPhase::Two);

    std::vector<Player*> candidates;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (InFight(member) && IsBot(member) && PlayerbotAI::IsHeal(member))
            candidates.push_back(member);
    }

    std::sort(candidates.begin(), candidates.end(), BetterTankHealer);
    if (!boss->IsInCombat() && candidates.size() > slots)
        candidates.resize(slots);

    std::vector<ObjectGuid> leaving;
    for (ObjectGuid const& guid : state.tankHealers)
    {
        auto const same = [&guid](Player* healer) { return healer->GetGUID() == guid; };
        if (std::none_of(candidates.begin(), candidates.end(), same))
            leaving.push_back(guid);
    }

    for (ObjectGuid const& guid : leaving)
        state.tankHealers.erase(guid);

    for (Player* candidate : candidates)
    {
        if (state.tankHealers.size() >= slots)
            break;

        state.tankHealers.insert(candidate->GetGUID());
    }

    while (state.tankHealers.size() > slots)
    {
        Player* worst = nullptr;
        for (ObjectGuid const& guid : state.tankHealers)
        {
            Player* healer = FindGroupMember(group, guid);
            if (healer && (!worst || BetterTankHealer(worst, healer)))
                worst = healer;
        }

        if (!worst)
            break;

        state.tankHealers.erase(worst->GetGUID());
    }
}

bool IsAlgalonTankHealer(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    return state && state->engaged && state->tankHealers.count(bot->GetGUID());
}

AlgalonHealPick GetAlgalonTankHealPick(PlayerbotAI* botAI)
{
    AlgalonHealPick pick;
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!state || !group || !state->engaged || !state->tankHealers.count(bot->GetGUID()) || IsAlgalonPhased(bot))
        return pick;

    std::vector<Player*> pair;
    for (ObjectGuid const& guid : state->swapPair)
        if (Player* tank = FindGroupMember(group, guid))
            pair.push_back(tank);

    Player* holder = GetAlgalonBossTank(botAI);
    if (std::find(pair.begin(), pair.end(), holder) == pair.end())
    {
        holder = nullptr;
        for (Player* tank : pair)
            if (CanStayOut(tank) && (!holder || tank->GetHealthPct() < holder->GetHealthPct()))
                holder = tank;
    }

    Player* partner = nullptr;
    for (Player* tank : pair)
        if (tank != holder)
            partner = tank;

    std::optional<bool> holderReach;
    std::optional<bool> partnerReach;
    auto const reachable = [&](Player* tank)
    {
        if (!tank)
            return false;

        std::optional<bool>& reach = tank == holder ? holderReach : partnerReach;
        if (!reach)
            reach = TankHealReachable(bot, tank);

        return *reach;
    };
    auto const below = [](Player* unit, float pct) { return unit && unit->GetHealthPct() < pct; };

    Player* const healer = HealerUnderLine(bot, *state, group);
    if (below(holder, ULDUAR_ALGALON_TANK_CRITICAL_PCT) && reachable(holder))
        pick = {holder, true};
    else if (!healer && below(bot, ULDUAR_ALGALON_TANK_HEALER_SELF_PCT))
        pick = {bot, true};
    else if (below(partner, ULDUAR_ALGALON_TANK_CRITICAL_PCT) && reachable(partner))
        pick = {partner, true};
    else if (healer)
        pick = {healer, true};
    else if (below(holder, ULDUAR_ALGALON_HOLDER_URGENT_PCT) && reachable(holder))
        pick = {holder, true};
    else
    {
        bool const holderNeeds = below(holder, ULDUAR_ALGALON_HOLDER_TOPOFF_PCT) && reachable(holder);
        bool const partnerNeeds = below(partner, ULDUAR_ALGALON_OFFTANK_TOPOFF_PCT) && reachable(partner);
        bool const partnerFirst = partnerNeeds && holderNeeds &&
                                  partner->GetHealthPct() + ULDUAR_ALGALON_OFFTANK_MARGIN_PCT <= holder->GetHealthPct();
        if (holderNeeds && !partnerFirst)
            pick.target = holder;
        else if (partnerNeeds)
            pick.target = partner;
    }

    return pick;
}

AlgalonHealPick GetAlgalonHealerFirstPick(PlayerbotAI* botAI)
{
    AlgalonHealPick pick;
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!state || !group || !state->engaged || state->tankHealers.count(bot->GetGUID()) || !PlayerbotAI::IsHeal(bot))
        return pick;

    AlgalonHealPick const low = RaidUnderLine(bot, *state, group);
    if (low.target)
    {
        Player* tank = nullptr;
        for (ObjectGuid const& guid : state->swapPair)
        {
            Player* member = FindGroupMember(group, guid);
            if (member && member->GetHealthPct() < ULDUAR_ALGALON_TANK_CRITICAL_PCT && TankHealReachable(bot, member) &&
                (!tank || member->GetHealthPct() < tank->GetHealthPct()))
                tank = member;
        }

        if (tank)
            pick = {tank, true};
        else
            pick = low;
    }

    return pick;
}

char const* GetAlgalonHealSpell(PlayerbotAI* botAI, AlgalonHealPick const& pick)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    Player* target = pick.target;
    if (!bot || !target)
        return nullptr;

    bool const onHolder = target != bot && GetAlgalonBossTank(botAI) == target;
    bool const shieldable = !target->HasAura(SPELL_ALGALON_WEAKENED_SOUL);
    std::vector<char const*> spells;
    switch (bot->getClass())
    {
        case CLASS_PALADIN:
            if (pick.critical)
            {
                bool const instantFlash = !CastTimeMs(botAI, "flash of light");
                spells = {"holy shock", instantFlash ? "flash of light" : "holy light",
                          instantFlash ? "holy light" : "flash of light"};
            }
            else
            {
                if (onHolder)
                    spells.push_back("sacred shield");
                spells.insert(spells.end(), {"holy light", "flash of light"});
            }
            break;
        case CLASS_PRIEST:
            if (pick.splash)
                spells.push_back("circle of healing");
            if (shieldable && !pick.raid)
                spells.push_back("power word: shield");
            if (pick.raid)
                spells.insert(spells.end(), {"penance", "flash heal", "renew"});
            else if (pick.critical)
                spells.insert(spells.end(), {"penance", "flash heal"});
            else
                spells.insert(spells.end(), {"prayer of mending", "renew", "penance", "greater heal", "flash heal"});
            break;
        case CLASS_DRUID:
            if (pick.splash)
                spells = {"wild growth", "swiftmend", "nourish", "regrowth"};
            else if (pick.critical)
                spells = {"swiftmend", "nourish", "regrowth"};
            else
                spells = {"lifebloom", "rejuvenation", "nourish", "regrowth"};
            break;
        case CLASS_SHAMAN:
            if (pick.splash)
                spells = {"riptide", "chain heal", "lesser healing wave", "healing wave"};
            else if (pick.critical)
                spells = {"riptide", "lesser healing wave", "healing wave"};
            else
            {
                if (onHolder && !botAI->HasAura("earth shield", target))
                    spells.push_back("earth shield");
                spells.insert(spells.end(), {"riptide", "healing wave", "lesser healing wave"});
            }
            break;
        default:
            break;
    }

    static std::set<std::string> const layers = {"sacred shield", "prayer of mending", "renew", "rejuvenation",
                                                 "riptide"};
    int32 const slack = AlgalonHideSlackMs(bot);
    for (char const* spell : spells)
    {
        if (layers.count(spell) && botAI->HasAura(spell, target, false, true))
            continue;

        if (!std::strcmp(spell, "lifebloom") && botAI->HasAura(spell, target, true, true))
            continue;

        if (slack != std::numeric_limits<int32>::max() &&
            static_cast<int32>(CastTimeMs(botAI, spell)) + ULDUAR_ALGALON_PREP_GCD_MS > slack)
            continue;

        if (botAI->CanCastSpell(spell, target))
            return spell;
    }

    return nullptr;
}

Player* GetAlgalonBeaconTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AlgalonEncounterState const* state = FindState(bot);
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!state || !group || bot->getClass() != CLASS_PALADIN || !IsAlgalonTankHealer(bot))
        return nullptr;

    Player* holder = GetAlgalonBossTank(botAI);
    if (!holder || !state->swapPair.count(holder->GetGUID()))
        holder = GetAlgalonPickupTank(botAI);

    Player* target = nullptr;
    for (ObjectGuid const& guid : state->swapPair)
    {
        Player* tank = FindGroupMember(group, guid);
        if (tank && tank != holder && TankHealReachable(bot, tank))
            target = tank;
    }

    if (!target && holder && TankHealReachable(bot, holder))
        target = holder;

    return target && !botAI->HasAura("beacon of light", target, false, true) ? target : nullptr;
}

bool IsAlgalonTankHealCriticalDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsAlgalonTankHealer(bot))
        return false;

    AlgalonHealPick const pick = GetAlgalonTankHealPick(botAI);
    return pick.critical && GetAlgalonHealSpell(botAI, pick);
}

bool IsAlgalonTankHealDue(PlayerbotAI* botAI, Player* bot)
{
    if (!IsAlgalonTankHealer(bot))
        return false;

    AlgalonHealPick const pick = GetAlgalonTankHealPick(botAI);
    return pick.target && !pick.critical && GetAlgalonHealSpell(botAI, pick);
}

bool IsAlgalonHealerFirstDue(PlayerbotAI* botAI, Player* bot)
{
    if (!AlgalonInPhaseOne(botAI) || IsAlgalonTankHealer(bot))
        return false;

    AlgalonHealPick const pick = GetAlgalonHealerFirstPick(botAI);
    return pick.target && GetAlgalonHealSpell(botAI, pick);
}

bool IsAlgalonTankBeaconDue(PlayerbotAI* botAI, Player* bot)
{
    if (bot->getClass() != CLASS_PALADIN || !IsAlgalonTankHealer(bot) || IsAlgalonPhased(bot) ||
        GetAlgalonTankHealPick(botAI).critical)
        return false;

    Player* target = GetAlgalonBeaconTarget(botAI);
    return target && botAI->CanCastSpell("beacon of light", target);
}
}
