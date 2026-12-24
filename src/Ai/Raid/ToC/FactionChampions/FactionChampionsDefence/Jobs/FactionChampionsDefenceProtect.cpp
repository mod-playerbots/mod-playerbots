/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsDefenceProtect.h"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <unordered_map>
#include <vector>

#include "FactionChampionsBallKite.h"
#include "FactionChampionsCommon.h"
#include "Player.h"
#include "Playerbots.h"
#include "RaidDefensive.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr uint32 PROTECT_MIN_ATTACKERS = 2;
constexpr float PROTECT_HEALTH_PCT = 60.0f;
constexpr float MELEE_HAND_HEALTH_PCT = 50.0f;
constexpr uint32 SPELL_FORBEARANCE = 25771;
constexpr std::array<uint32, 3> HAND_OF_PROTECTION_RANKS = {10278, 5599, 1022};
constexpr uint32 SPELL_PAIN_SUPPRESSION = 33206;
constexpr uint32 SPELL_GUARDIAN_SPIRIT = 47788;
constexpr uint32 SPELL_HAND_OF_SACRIFICE = 6940;
constexpr uint32 SPELL_DIVINE_SACRIFICE = 64205;
constexpr uint32 SPELL_DIVINE_GUARDIAN = 70940;
constexpr float HAND_RANGE = 30.0f;
constexpr uint32 SPELL_HAND_OF_FREEDOM_PLAYER = 1044;
constexpr float FREEDOM_CHASER_REACH = 15.0f;
constexpr float PRIEST_EXTERNAL_RANGE = 40.0f;
constexpr float SACRIFICE_MIN_HEALTH_PCT = 50.0f;
constexpr std::array<uint32, 5> LAY_ON_HANDS_RANKS = {48788, 27154, 10310, 2800, 633};
constexpr float LAY_ON_HANDS_PCT = 20.0f;
constexpr uint32 LAY_ON_HANDS_GAP_MS = 15000;
constexpr uint32 LAY_ON_HANDS_HOLD_MS = 2000;
constexpr float LAY_ON_HANDS_RANGE = 40.0f;

bool HasAnyAura(Unit* unit, std::initializer_list<uint32> spells)
{
    return std::any_of(spells.begin(), spells.end(), [unit](uint32 spellId) { return unit->HasAura(spellId); });
}

bool ProtectCovered(Player* member)
{
    return member->IsImmunedToDamage(SPELL_SCHOOL_MASK_NORMAL) ||
           HasAnyAura(member, {HAND_OF_PROTECTION_RANKS[0], HAND_OF_PROTECTION_RANKS[1], HAND_OF_PROTECTION_RANKS[2],
                               SPELL_PAIN_SUPPRESSION, SPELL_GUARDIAN_SPIRIT, SPELL_HAND_OF_SACRIFICE});
}

bool HandOfProtectionFits(Member const& member)
{
    Player* player = member.player;
    if (IsTankMember(player) || player->HasAura(SPELL_FORBEARANCE))
        return false;

    return member.healer || PlayerbotAI::IsRanged(player) || player->GetHealthPct() <= MELEE_HAND_HEALTH_PCT;
}

uint32 ReadyExternal(Player* caster, Player* member, bool handOfProtection, bool others)
{
    bool const self = caster == member;
    float const distance = self ? 0.0f : caster->GetExactDist(member);
    switch (caster->getClass())
    {
        case CLASS_PALADIN:
        {
            uint32 const rank = FirstKnownRank(caster, HAND_OF_PROTECTION_RANKS);
            if (handOfProtection && distance <= HAND_RANGE && SpellReady(caster, rank))
                return rank;

            bool const canSacrifice = others && !self && distance <= HAND_RANGE &&
                                      caster->GetHealthPct() >= SACRIFICE_MIN_HEALTH_PCT;
            return canSacrifice && SpellReady(caster, SPELL_HAND_OF_SACRIFICE) ? SPELL_HAND_OF_SACRIFICE : 0;
        }
        case CLASS_PRIEST:
            if (!others || distance > PRIEST_EXTERNAL_RANGE)
                return 0;

            if (SpellReady(caster, SPELL_PAIN_SUPPRESSION))
                return SPELL_PAIN_SUPPRESSION;

            return SpellReady(caster, SPELL_GUARDIAN_SPIRIT) ? SPELL_GUARDIAN_SPIRIT : 0;
        default:
            return 0;
    }
}

uint32 ExternalRank(uint32 spellId)
{
    if (std::find(HAND_OF_PROTECTION_RANKS.begin(), HAND_OF_PROTECTION_RANKS.end(), spellId) !=
        HAND_OF_PROTECTION_RANKS.end())
        return 0;

    switch (spellId)
    {
        case SPELL_PAIN_SUPPRESSION:
            return 1;
        case SPELL_GUARDIAN_SPIRIT:
            return 2;
        default:
            return 3;
    }
}

void DealDivineSacrifice(FactionChampionsDefenceState& state, std::vector<Member> const& members,
                         std::vector<Member> const& focused, std::unordered_map<ObjectGuid, uint32> const& attackers,
                         std::vector<Member> const& casters, std::vector<bool>& taken)
{
    SpellInfo const* guardian = sSpellMgr->GetSpellInfo(SPELL_DIVINE_GUARDIAN);
    float const reach = guardian ? guardian->Effects[EFFECT_0].CalcRadius() : 0.0f;
    if (reach <= 0.0f || std::any_of(members.begin(), members.end(), [](Member const& member)
                                     { return member.player->HasAura(SPELL_DIVINE_GUARDIAN); }))
        return;

    for (Member const& member : focused)
    {
        auto const hits = attackers.find(member.player->GetGUID());
        if (hits == attackers.end() || hits->second < FOCUS_PREEMPT_CHAMPIONS || IsTankMember(member.player) ||
            std::any_of(state.protects.begin(), state.protects.end(),
                        [&member](auto const& duty) { return duty.second.target == member.player->GetGUID(); }))
            continue;

        for (size_t i = 0; i < casters.size(); ++i)
        {
            Player* caster = casters[i].player;
            if (taken[i] || caster->getClass() != CLASS_PALADIN || !RaidHasDivineGuardian(caster) ||
                caster->GetHealthPct() < SACRIFICE_MIN_HEALTH_PCT || !SpellReady(caster, SPELL_DIVINE_SACRIFICE) ||
                caster->GetExactDist(member.player) > reach)
                continue;

            state.protects[caster->GetGUID()] = {member.player->GetGUID(), SPELL_DIVINE_SACRIFICE};
            taken[i] = true;
            return;
        }
    }
}

bool ChampionRootOrSnare(Player* member)
{
    uint64 const freed = (1ULL << MECHANIC_ROOT) | (1ULL << MECHANIC_SNARE);
    for (auto const& applied : member->GetAppliedAuras())
    {
        Aura const* aura = applied.second->GetBase();
        ObjectGuid const caster = aura->GetCasterGUID();
        if (caster.IsCreature() && IsFactionChampion(caster.GetEntry()) &&
            (aura->GetSpellInfo()->GetAllEffectsMechanicMask() & freed))
            return true;
    }

    return false;
}
}

void UpdateProtect(FactionChampionsDefenceState& state, std::vector<Member> const& members,
                   std::vector<Unit*> const& champions)
{
    state.protects.clear();

    std::unordered_map<ObjectGuid, uint32> attackers;
    for (Unit* champion : champions)
    {
        if (champion->HasUnitState(UNIT_STATE_LOST_CONTROL))
            continue;

        Unit* victim = champion->GetVictim();
        if (!victim || !victim->IsPlayer() ||
            (IsFactionChampionMelee(champion->GetEntry()) &&
             champion->GetExactDist2d(victim) > FactionChampionsSwingReach(champion, victim)))
            continue;

        ++attackers[victim->GetGUID()];
    }

    for (auto const& entry : state.predicted)
    {
        uint32& count = attackers[entry.first];
        count = std::max(count, entry.second);
    }

    std::vector<Member> focused;
    std::unordered_map<ObjectGuid, bool> othersFor;
    std::unordered_map<ObjectGuid, bool> handFor;
    for (Member const& member : members)
    {
        auto const hits = attackers.find(member.player->GetGUID());
        if (hits == attackers.end() || ProtectCovered(member.player))
            continue;

        float const health = member.player->GetHealthPct();
        bool const others = (hits->second >= FOCUS_PREEMPT_CHAMPIONS && !IsTankMember(member.player)) ||
                            (hits->second >= PROTECT_MIN_ATTACKERS && health <= PROTECT_HEALTH_PCT);
        bool const hand = hits->second >= FOCUS_PREEMPT_CHAMPIONS && HandOfProtectionFits(member);
        if (others || hand)
        {
            focused.push_back(member);
            othersFor[member.player->GetGUID()] = others;
            handFor[member.player->GetGUID()] = hand;
        }
    }

    std::sort(focused.begin(), focused.end(),
              [](Member const& a, Member const& b)
              {
                  if (a.healer != b.healer)
                      return a.healer;

                  if (a.player->GetHealthPct() != b.player->GetHealthPct())
                      return a.player->GetHealthPct() < b.player->GetHealthPct();

                  return a.player->GetGUID() < b.player->GetGUID();
              });

    std::vector<Member> casters;
    for (Member const& member : members)
    {
        uint8 const playerClass = member.player->getClass();
        if ((playerClass == CLASS_PALADIN || playerClass == CLASS_PRIEST) && GET_PLAYERBOT_AI(member.player) &&
            FreeToAct(member.player))
            casters.push_back(member);
    }

    SortByRole(casters, false);
    std::vector<bool> taken(casters.size(), false);
    auto const casterIndex = [&casters](ObjectGuid guid)
    {
        for (size_t i = 0; i < casters.size(); ++i)
            if (casters[i].player->GetGUID() == guid)
                return i;

        return casters.size();
    };

    uint32 const now = getMSTime();
    for (auto it = state.layOnHandsDuties.begin(); it != state.layOnHandsDuties.end();)
    {
        auto const caster = FindMember(members, it->first);
        auto const member = FindMember(members, it->second.member);
        if (caster == members.end() || member == members.end() ||
            caster->player->GetSpellHistory()->HasCooldown(it->second.spellId) ||
            getMSTimeDiff(it->second.sinceMs, now) >= LAY_ON_HANDS_HOLD_MS)
        {
            it = state.layOnHandsDuties.erase(it);
            continue;
        }

        state.protects[it->first] = {it->second.member, it->second.spellId};
        size_t const i = casterIndex(it->first);
        if (i < casters.size())
            taken[i] = true;

        ++it;
    }

    for (Member const& member : focused)
    {
        bool const handOfProtection = handFor[member.player->GetGUID()];
        bool const others = othersFor[member.player->GetGUID()];
        size_t chosen = casters.size();
        uint32 chosenSpell = 0;
        for (size_t i = 0; i < casters.size(); ++i)
        {
            if (taken[i])
                continue;

            Player* caster = casters[i].player;
            uint32 const spellId = ReadyExternal(caster, member.player, handOfProtection, others);
            if (!spellId || (chosenSpell && ExternalRank(spellId) >= ExternalRank(chosenSpell)))
                continue;

            if (caster != member.player && !caster->IsWithinLOSInMap(member.player))
                continue;

            chosen = i;
            chosenSpell = spellId;
        }

        if (chosen == casters.size())
            continue;

        state.protects[casters[chosen].player->GetGUID()] = {member.player->GetGUID(), chosenSpell};
        taken[chosen] = true;
    }

    DealDivineSacrifice(state, members, focused, attackers, casters, taken);

    std::vector<Member> dying;
    for (Member const& member : members)
    {
        Player* player = member.player;
        auto const last = state.layOnHands.find(player->GetGUID());
        if (player->GetHealthPct() > LAY_ON_HANDS_PCT || ProtectCovered(player) ||
            (last != state.layOnHands.end() && getMSTimeDiff(last->second, now) < LAY_ON_HANDS_GAP_MS) ||
            std::none_of(champions.begin(), champions.end(),
                         [player](Unit* champion) { return champion->GetVictim() == player; }))
            continue;

        dying.push_back(member);
    }

    std::sort(dying.begin(), dying.end(),
              [](Member const& a, Member const& b)
              {
                  if (a.healer != b.healer)
                      return a.healer;

                  return a.player->GetHealthPct() < b.player->GetHealthPct();
              });

    for (Member const& member : dying)
    {
        for (size_t i = 0; i < casters.size(); ++i)
        {
            Player* caster = casters[i].player;
            if (taken[i] || caster == member.player || caster->getClass() != CLASS_PALADIN)
                continue;

            uint32 const rank = FirstKnownRank(caster, LAY_ON_HANDS_RANKS);
            if (!SpellReady(caster, rank) || caster->GetExactDist(member.player) > LAY_ON_HANDS_RANGE ||
                !caster->IsWithinLOSInMap(member.player))
                continue;

            state.protects[caster->GetGUID()] = {member.player->GetGUID(), rank};
            state.layOnHandsDuties[caster->GetGUID()] = {member.player->GetGUID(), rank, now};
            state.layOnHands[member.player->GetGUID()] = now;
            taken[i] = true;
            break;
        }
    }
}

void UpdateFreedom(FactionChampionsDefenceState& state, std::vector<Member> const& members,
                   std::vector<Unit*> const& champions)
{
    state.freedoms.clear();

    std::vector<Member> held;
    for (Member const& member : members)
    {
        Player* player = member.player;
        if (player->HasAura(SPELL_HAND_OF_FREEDOM_PLAYER) || !ChampionRootOrSnare(player))
            continue;

        if (std::any_of(champions.begin(), champions.end(),
                        [player](Unit* champion)
                        {
                            return FactionChampionsKitesFrom(player, champion) &&
                                   player->GetExactDist2d(champion) <= FREEDOM_CHASER_REACH;
                        }))
            held.push_back(member);
    }

    if (held.empty())
        return;

    std::sort(held.begin(), held.end(),
              [](Member const& a, Member const& b)
              {
                  if (a.healer != b.healer)
                      return a.healer;

                  if (a.player->GetHealthPct() != b.player->GetHealthPct())
                      return a.player->GetHealthPct() < b.player->GetHealthPct();

                  return a.player->GetGUID() < b.player->GetGUID();
              });

    std::vector<Player*> paladins;
    for (Member const& member : members)
    {
        Player* player = member.player;
        if (player->getClass() == CLASS_PALADIN && GET_PLAYERBOT_AI(player) && FreeToAct(player) &&
            !state.protects.count(player->GetGUID()) && SpellReady(player, SPELL_HAND_OF_FREEDOM_PLAYER))
            paladins.push_back(player);
    }

    std::vector<bool> taken(paladins.size(), false);
    for (Member const& member : held)
    {
        size_t chosen = paladins.size();
        for (size_t i = 0; i < paladins.size(); ++i)
        {
            Player* paladin = paladins[i];
            if (taken[i] || !paladin->IsWithinDistInMap(member.player, HAND_RANGE) ||
                !paladin->IsWithinLOSInMap(member.player))
                continue;

            if (chosen == paladins.size() ||
                paladin->GetExactDist2d(member.player) < paladins[chosen]->GetExactDist2d(member.player))
                chosen = i;
        }

        if (chosen == paladins.size())
            continue;

        state.freedoms[paladins[chosen]->GetGUID()] = {member.player->GetGUID(), SPELL_HAND_OF_FREEDOM_PLAYER};
        taken[chosen] = true;
    }
}

Unit* FactionChampionsProtectTarget(PlayerbotAI* botAI, uint32& spellId)
{
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    Unit* member = state ? DutyTarget(state->protects, botAI->GetBot(), spellId) : nullptr;
    return member && member->IsAlive() ? member : nullptr;
}

Unit* FactionChampionsFreedomTarget(PlayerbotAI* botAI, uint32& spellId)
{
    if (!botAI || botAI->GetBot()->getClass() != CLASS_PALADIN)
        return nullptr;

    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    Unit* member = state ? DutyTarget(state->freedoms, botAI->GetBot(), spellId) : nullptr;
    return member && member->IsAlive() ? member : nullptr;
}
}
