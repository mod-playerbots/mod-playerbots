/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonHealing.h"
#include "AiFactory.h"
#include "AlgalonExplosions.h"
#include "AlgalonHide.h"
#include "AlgalonTanks.h"
#include "Creature.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>
#include <map>
#include <string_view>
#include <utility>

namespace UldAlgalon
{
namespace
{
struct AlgalonHealPick
{
    Player* target = nullptr;
    bool critical = false;
    bool raid = false;
    bool splash = false;
};

std::pair<uint8, ObjectGuid> TankHealerRank(Player* healer)
{
    switch (healer->getClass())
    {
        case CLASS_PALADIN:
            return {0, healer->GetGUID()};
        case CLASS_PRIEST:
            return {AiFactory::GetPlayerSpecTab(healer) == PRIEST_TAB_DISCIPLINE ? 1 : 4, healer->GetGUID()};
        case CLASS_DRUID:
            return {2, healer->GetGUID()};
        case CLASS_SHAMAN:
            return {3, healer->GetGUID()};
        default:
            return {5, healer->GetGUID()};
    }
}

uint8 TankHealerSlots(Player* bot, Group* group, bool stars)
{
    uint8 healers = 0;
    for (Player* member : Fighters(group))
        if (PlayerbotAI::IsHeal(member))
            ++healers;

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

float HealthOf(Player* member) { return member->GetHealthPct(); }

int32 CastTimeMs(Player* bot, char const* spell)
{
    uint32 const spellId = SpellIdOf(bot, spell);
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info ? static_cast<int32>(info->CalcCastTime(bot)) : 0;
}

bool HealerFirstOpen(Player* bot, AlgalonEncounterState const& state)
{
    return state.phase == AlgalonPhase::One && !state.healerFirst.IsEmpty() && !IsAlgalonPhased(bot);
}

Player* HealerUnderLine(Player* bot, AlgalonEncounterState const& state, Group* group)
{
    if (!HealerFirstOpen(bot, state))
        return nullptr;

    auto const low = [bot](Player* member)
    {
        return PlayerbotAI::IsHeal(member) && !member->HasSpiritOfRedemptionAura() &&
               UnderExplosionLine(member, member->GetHealth()) && TankHealReachable(bot, member);
    };
    return Lowest(Unphased(group), low, [](Player* member) { return member->GetHealth(); });
}

std::map<ObjectGuid, uint32> HealsInFlight(Player* bot, Group* group)
{
    std::map<ObjectGuid, uint32> heals;
    for (Player* member : Fighters(group))
    {
        Spell const* cast = member != bot ? member->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
        if (cast && cast->getState() == SPELL_STATE_PREPARING && cast->GetSpellInfo()->HasEffect(SPELL_EFFECT_HEAL))
            heals[cast->m_targets.GetUnitTargetGUID()] += ULDUAR_ALGALON_HEAL_IN_FLIGHT;
    }

    return heals;
}

AlgalonHealPick RaidUnderLine(Player* bot, AlgalonEncounterState const& state, Group* group)
{
    if (!HealerFirstOpen(bot, state))
        return {};

    std::map<ObjectGuid, uint32> const inFlight = HealsInFlight(bot, group);
    std::vector<std::pair<Player*, uint32>> low;
    for (Player* member : Unphased(group))
    {
        auto const heal = inFlight.find(member->GetGUID());
        uint32 const health = member->GetHealth() + (heal != inFlight.end() ? heal->second : 0);
        if (!member->HasSpiritOfRedemptionAura() && UnderExplosionLine(member, health))
            low.emplace_back(member, health);
    }

    auto const healersFirst = [](std::pair<Player*, uint32> const& hurt)
    { return std::make_pair(!PlayerbotAI::IsHeal(hurt.first), hurt.second); };
    auto const reachable = [bot](std::pair<Player*, uint32> const& hurt)
    { return TankHealReachable(bot, hurt.first); };
    std::pair<Player*, uint32> const* pick = Cheapest(low, healersFirst, reachable);
    if (!pick)
        return {};

    bool const raid = !PlayerbotAI::IsHeal(pick->first);
    auto const splashed = [pick](std::pair<Player*, uint32> const& hurt)
    { return pick->first->GetExactDist2d(hurt.first) <= ULDUAR_ALGALON_HEAL_SPLASH_RADIUS; };
    return {pick->first, true, raid,
            raid && std::count_if(low.begin(), low.end(), splashed) >= ULDUAR_ALGALON_HEAL_SPLASH_MIN};
}

AlgalonHealPick TankHealPick(Player* bot)
{
    AlgalonEncounterState const* state = IsAlgalonTankHealer(bot) ? FindState(bot) : nullptr;
    Group* group = bot->GetGroup();
    if (!state || !group || IsAlgalonPhased(bot))
        return {};

    std::vector<Player*> const pair = PairTanks(group, *state);
    Player* holder = GetAlgalonBossTank(bot);
    if (std::find(pair.begin(), pair.end(), holder) == pair.end())
        holder = Lowest(pair, CanStayOut, HealthOf);

    Player* partner = nullptr;
    for (Player* tank : pair)
        if (tank != holder)
            partner = tank;

    std::optional<bool> holderReach;
    std::optional<bool> partnerReach;
    auto const below = [](Player* tank, float pct) { return tank && tank->GetHealthPct() < pct; };
    auto const needs = [&](Player* tank, float pct)
    {
        return below(tank, pct) &&
               Once(tank == holder ? holderReach : partnerReach, [&] { return TankHealReachable(bot, tank); });
    };

    Player* const healer = HealerUnderLine(bot, *state, group);
    if (needs(holder, ULDUAR_ALGALON_TANK_CRITICAL_PCT))
        return {holder, true};

    if (!healer && below(bot, ULDUAR_ALGALON_TANK_HEALER_SELF_PCT))
        return {bot, true};

    if (needs(partner, ULDUAR_ALGALON_TANK_CRITICAL_PCT))
        return {partner, true};

    if (healer)
        return {healer, true};

    if (needs(holder, ULDUAR_ALGALON_HOLDER_URGENT_PCT))
        return {holder, true};

    bool const holderNeeds = needs(holder, ULDUAR_ALGALON_HOLDER_TOPOFF_PCT);
    bool const partnerNeeds = needs(partner, ULDUAR_ALGALON_OFFTANK_TOPOFF_PCT);
    bool const partnerFirst = partnerNeeds && holderNeeds &&
                              partner->GetHealthPct() + ULDUAR_ALGALON_OFFTANK_MARGIN_PCT <= holder->GetHealthPct();
    if (holderNeeds && !partnerFirst)
        return {holder, false};

    return {partnerNeeds ? partner : nullptr, false};
}

AlgalonHealPick HealerFirstPick(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    Group* group = bot->GetGroup();
    if (!state || !group || state->tankHealers.count(bot->GetGUID()) || !PlayerbotAI::IsHeal(bot))
        return {};

    AlgalonHealPick pick = RaidUnderLine(bot, *state, group);
    if (!pick.target)
        return pick;

    auto const critical = [bot](Player* tank)
    { return tank->GetHealthPct() < ULDUAR_ALGALON_TANK_CRITICAL_PCT && TankHealReachable(bot, tank); };
    if (Player* tank = Lowest(PairTanks(group, *state), critical, HealthOf))
        pick = {tank, true};

    return pick;
}

std::vector<char const*> HealsFor(Player* bot, AlgalonHealPick const& pick)
{
    switch (bot->getClass())
    {
        case CLASS_PALADIN:
            if (!pick.critical)
                return {"sacred shield", "holy light", "flash of light"};

            if (CastTimeMs(bot, "flash of light"))
                return {"holy shock", "holy light", "flash of light"};

            return {"holy shock", "flash of light", "holy light"};
        case CLASS_PRIEST:
            if (pick.raid)
                return {"circle of healing", "penance", "flash heal", "renew"};

            if (pick.critical)
                return {"power word: shield", "penance", "flash heal"};

            return {"power word: shield", "prayer of mending", "renew", "penance", "greater heal", "flash heal"};
        case CLASS_DRUID:
            if (pick.splash)
                return {"wild growth", "swiftmend", "nourish", "regrowth"};

            if (pick.critical)
                return {"swiftmend", "nourish", "regrowth"};

            return {"lifebloom", "rejuvenation", "nourish", "regrowth"};
        case CLASS_SHAMAN:
            if (pick.splash)
                return {"riptide", "chain heal", "lesser healing wave", "healing wave"};

            if (pick.critical)
                return {"riptide", "lesser healing wave", "healing wave"};

            return {"earth shield", "riptide", "healing wave", "lesser healing wave"};
        default:
            return {};
    }
}

char const* HealSpell(Player* bot, AlgalonHealPick const& pick)
{
    Player* target = pick.target;
    if (!target)
        return nullptr;

    PlayerbotAI* botAI = AiOf(bot);
    bool const onHolder = target != bot && GetAlgalonBossTank(bot) == target;
    auto const wasted = [&](std::string_view spell)
    {
        if (spell == "circle of healing")
            return !pick.splash;

        if (spell == "power word: shield")
            return target->HasAura(SPELL_ALGALON_WEAKENED_SOUL);

        if (spell == "earth shield")
            return !onHolder || botAI->HasAura("earth shield", target);

        if (spell == "lifebloom")
            return botAI->HasAura("lifebloom", target, true, true);

        if (spell == "sacred shield" && !onHolder)
            return true;

        bool const layer = spell == "sacred shield" || spell == "prayer of mending" || spell == "renew" ||
                           spell == "rejuvenation" || spell == "riptide";
        return layer && botAI->HasAura(std::string(spell), target, false, true);
    };

    int32 const slack = AlgalonHideSlackMs(bot);
    for (char const* spell : HealsFor(bot, pick))
        if (!wasted(spell) && CastTimeMs(bot, spell) + ULDUAR_ALGALON_PREP_GCD_MS <= slack &&
            botAI->CanCastSpell(spell, target))
            return spell;

    return nullptr;
}

Player* BeaconTarget(Player* bot)
{
    AlgalonEncounterState const* state = FindState(bot);
    if (!state || bot->getClass() != CLASS_PALADIN || !IsAlgalonTankHealer(bot))
        return nullptr;

    Player* holder = GetAlgalonBossTank(bot);
    if (!holder || !state->swapPair.count(holder->GetGUID()))
        holder = GetAlgalonPickupTank(bot);

    Player* target = nullptr;
    for (Player* tank : PairTanks(bot->GetGroup(), *state))
        if (tank != holder && TankHealReachable(bot, tank))
            target = tank;

    if (!target && TankHealReachable(bot, holder))
        target = holder;

    return target && !AiOf(bot)->HasAura("beacon of light", target, false, true) ? target : nullptr;
}
}

void EnsureTankHealers(Player* bot, Creature* boss, AlgalonEncounterState& state)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    uint8 const slots = TankHealerSlots(bot, group, state.phase != AlgalonPhase::Two);
    std::vector<Player*> healers;
    for (Player* member : Fighters(group))
        if (IsBot(member) && PlayerbotAI::IsHeal(member))
            healers.push_back(member);

    SortBy(healers, TankHealerRank);
    if (!boss->IsInCombat() && healers.size() > slots)
        healers.resize(slots);

    DropFrom(state.tankHealers, [&](ObjectGuid const& guid)
             { return std::find(healers.begin(), healers.end(), FindGroupMember(group, guid)) == healers.end(); });

    for (Player* healer : healers)
        if (state.tankHealers.size() < slots)
            state.tankHealers.insert(healer->GetGUID());

    for (auto worst = healers.rbegin(); worst != healers.rend() && state.tankHealers.size() > slots; ++worst)
        state.tankHealers.erase((*worst)->GetGUID());
}

bool IsAlgalonTankHealer(Player* bot)
{
    AlgalonEncounterState const* state = EngagedState(bot);
    return state && state->tankHealers.count(bot->GetGUID());
}

bool IsAlgalonTankHealCriticalDue(Player* bot)
{
    AlgalonHealPick const pick = TankHealPick(bot);
    return pick.critical && HealSpell(bot, pick);
}

bool IsAlgalonTankHealDue(Player* bot)
{
    AlgalonHealPick const pick = TankHealPick(bot);
    return !pick.critical && HealSpell(bot, pick);
}

bool HealTanks(Player* bot)
{
    AlgalonHealPick const pick = TankHealPick(bot);
    return CastOn(bot, HealSpell(bot, pick), pick.target);
}

bool IsAlgalonHealerFirstDue(Player* bot)
{
    return AlgalonInPhaseOne(bot) && !IsAlgalonTankHealer(bot) && HealSpell(bot, HealerFirstPick(bot));
}

bool HealUnderLine(Player* bot)
{
    AlgalonHealPick const pick = HealerFirstPick(bot);
    return CastOn(bot, HealSpell(bot, pick), pick.target);
}

bool IsAlgalonTankBeaconDue(Player* bot)
{
    if (bot->getClass() != CLASS_PALADIN || !IsAlgalonTankHealer(bot) || IsAlgalonPhased(bot) ||
        TankHealPick(bot).critical)
        return false;

    Player* target = BeaconTarget(bot);
    return target && AiOf(bot)->CanCastSpell("beacon of light", target);
}

bool BeaconTank(Player* bot) { return CastOn(bot, "beacon of light", BeaconTarget(bot)); }
}
