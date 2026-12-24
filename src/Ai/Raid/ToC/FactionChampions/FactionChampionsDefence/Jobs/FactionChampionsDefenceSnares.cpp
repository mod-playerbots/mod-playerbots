/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsDefenceSnares.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include "Creature.h"
#include "FactionChampionsBallKite.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsCrowdControl.h"
#include "FactionChampionsIce.h"
#include "FactionChampionsTargets.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ToCData.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr float PIERCING_HOWL_RADIUS = 10.0f;

constexpr float CONCUSSIVE_SHOT_RANGE = 35.0f;
constexpr float FROST_SHOCK_RANGE = 25.0f;
constexpr uint32 SPELL_HAMSTRING = 1715;
constexpr uint32 SPELL_PIERCING_HOWL = 12323;

constexpr float ICE_STAND = 15.0f;
constexpr float ICE_ARRIVE = 2.0f;
constexpr uint32 SPELL_WING_CLIP = 2974;
constexpr uint32 SPELL_CONCUSSIVE_SHOT = 5116;
constexpr std::array<uint32, 7> FROST_SHOCK_RANKS = {49236, 49235, 25464, 10473, 10472, 8058, 8056};

uint32 ReadySnare(Player* snarer, Unit* champion)
{
    bool const inMelee = snarer->IsWithinMeleeRange(champion);
    switch (snarer->getClass())
    {
        case CLASS_WARRIOR:
            if (inMelee && SpellReady(snarer, SPELL_HAMSTRING))
                return SPELL_HAMSTRING;

            return snarer->GetExactDist2d(champion) <= PIERCING_HOWL_RADIUS && SpellReady(snarer, SPELL_PIERCING_HOWL)
                       ? SPELL_PIERCING_HOWL
                       : 0;
        case CLASS_DEATH_KNIGHT:
            return snarer->IsWithinCombatRange(champion, CHAINS_OF_ICE_RANGE) &&
                           SpellReady(snarer, SPELL_CHAINS_OF_ICE) && FrostRuneReady(snarer)
                       ? SPELL_CHAINS_OF_ICE
                       : 0;
        case CLASS_HUNTER:
            if (inMelee)
                return SpellReady(snarer, SPELL_WING_CLIP) ? SPELL_WING_CLIP : 0;

            return snarer->IsWithinCombatRange(champion, CONCUSSIVE_SHOT_RANGE) &&
                           SpellReady(snarer, SPELL_CONCUSSIVE_SHOT)
                       ? SPELL_CONCUSSIVE_SHOT
                       : 0;
        case CLASS_SHAMAN:
        {
            uint32 const rank = FirstKnownRank(snarer, FROST_SHOCK_RANKS);
            return snarer->IsWithinCombatRange(champion, FROST_SHOCK_RANGE) && SpellReady(snarer, rank) ? rank : 0;
        }
        default:
            return 0;
    }
}

Unit* IceDue(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    Unit* champion = bot ? FactionChampionsIceTarget(botAI) : nullptr;
    if (!champion)
        return nullptr;

    if (OwnChainsHold(bot, champion))
        return nullptr;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(SPELL_CHAINS_OF_ICE);
    if (!info || champion->IsImmunedToSpell(info) || SnareImmune(champion) || MidJump(champion) ||
        champion->HasUnitState(UNIT_STATE_LOST_CONTROL) || FactionChampionsCcProtected(botAI, champion))
        return nullptr;

    return champion;
}
}

void UpdateSnares(FactionChampionsDefenceState& state, PlayerbotAI* botAI, std::vector<Member> const& members,
                  std::vector<Unit*> const& champions)
{
    state.snares.clear();

    struct Needy
    {
        Unit* champion;
        bool healerVictim;
        float victimHealth;
    };

    std::vector<Needy> needy;
    for (Unit* champion : champions)
    {
        if (!IsFactionChampionMelee(champion->GetEntry()) || champion->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
            champion->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED) || SnareImmune(champion))
            continue;

        Unit* victim = champion->GetVictim();
        auto const member = victim ? FindMember(members, victim->GetGUID()) : members.end();
        bool const kited = member != members.end() && FactionChampionsKitesFrom(member->player, champion);
        bool const loose = FactionChampionsIsEscapee(botAI, champion);
        if (!kited && !loose)
            continue;

        needy.push_back({champion, kited && member->healer, kited ? victim->GetHealthPct() : 100.0f});
    }

    if (needy.empty())
        return;

    std::sort(needy.begin(), needy.end(),
              [](Needy const& a, Needy const& b)
              {
                  if (a.healerVictim != b.healerVictim)
                      return a.healerVictim;

                  if (a.victimHealth != b.victimHealth)
                      return a.victimHealth < b.victimHealth;

                  return a.champion->GetGUID() < b.champion->GetGUID();
              });

    std::vector<Player*> snarers;
    for (Member const& member : members)
        if (!member.healer && member.player->GetGUID() != state.grip.dk &&
            !state.walls.count(member.player->GetGUID()) && FreeToAct(member.player) &&
            GET_PLAYERBOT_AI(member.player) && FactionChampionsIceDutyOf(member.player).IsEmpty())
            snarers.push_back(member.player);

    std::vector<bool> taken(snarers.size(), false);
    for (Needy const& entry : needy)
    {
        Unit* champion = entry.champion;
        std::vector<std::pair<float, size_t>> byDistance;
        for (size_t i = 0; i < snarers.size(); ++i)
            if (!taken[i])
                byDistance.push_back({snarers[i]->GetExactDist2d(champion), i});

        std::sort(byDistance.begin(), byDistance.end());
        for (auto const& nearest : byDistance)
        {
            size_t const i = nearest.second;
            Player* snarer = snarers[i];
            uint32 const spellId = ReadySnare(snarer, champion);
            SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
            if (!info || champion->IsImmunedToSpell(info) || !snarer->IsWithinLOSInMap(champion))
                continue;

            state.snares[snarer->GetGUID()] = {champion->GetGUID(), spellId};
            taken[i] = true;
            break;
        }
    }
}

Unit* FactionChampionsSnareTarget(PlayerbotAI* botAI, uint32& spellId)
{
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    Unit* champion = state ? DutyTarget(state->snares, botAI->GetBot(), spellId) : nullptr;
    return champion && champion->IsAlive() ? champion : nullptr;
}

Unit* FactionChampionsIceChains(PlayerbotAI* botAI, uint32& spellId)
{
    spellId = 0;
    Unit* champion = IceDue(botAI);
    Player* bot = champion ? botAI->GetBot() : nullptr;
    if (!bot || !FreeToAct(bot) || !SpellReady(bot, SPELL_CHAINS_OF_ICE) || !FrostRuneReady(bot) ||
        !bot->IsWithinCombatRange(champion, CHAINS_OF_ICE_RANGE) || !bot->IsWithinLOSInMap(champion))
        return nullptr;

    spellId = SPELL_CHAINS_OF_ICE;
    return champion;
}

bool FactionChampionsIceReach(PlayerbotAI* botAI, Position& stand)
{
    Unit* champion = IceDue(botAI);
    Player* bot = champion ? botAI->GetBot() : nullptr;
    FactionChampionsDefenceState const* state = bot ? DefenceOf(botAI) : nullptr;
    if (!state || !InControl(bot) || bot->HasAuraType(SPELL_AURA_MOD_ROOT) || !FrostRuneReady(bot) ||
        (bot->IsWithinCombatRange(champion, CHAINS_OF_ICE_RANGE) && bot->IsWithinLOSInMap(champion)))
        return false;

    float const base = champion->GetAngle(bot);
    for (float turn : {0.0f, 30.0f, -30.0f, 60.0f, -60.0f, 90.0f, -90.0f})
    {
        float const angle = base + turn * static_cast<float>(M_PI) / 180.0f;
        Position const spot(champion->GetPositionX() + ICE_STAND * std::cos(angle),
                            champion->GetPositionY() + ICE_STAND * std::sin(angle), champion->GetPositionZ());
        if (ARENA_CENTER.GetExactDist2d(spot) > ARENA_FLOOR_RADIUS ||
            std::any_of(state->hazards.begin(), state->hazards.end(), [&spot](HazardSource const& source)
                        { return spot.GetExactDist2d(source.pos) < source.clearance; }))
            continue;

        if (bot->GetExactDist2d(&spot) <= ICE_ARRIVE)
            return false;

        stand = spot;
        return true;
    }

    return false;
}
}
