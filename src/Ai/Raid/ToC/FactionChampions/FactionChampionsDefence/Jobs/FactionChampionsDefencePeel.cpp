/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsDefencePeel.h"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include "Creature.h"
#include "FactionChampionsCommon.h"
#include "FactionChampionsCrowdControl.h"
#include "FactionChampionsTargets.h"
#include "Pet.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr float PEEL_VICTIM_MARGIN = 2.25f;
constexpr uint32 PEEL_BLADESTORM_UNITS = 2;
constexpr float FROST_NOVA_REACH = 9.0f;
constexpr float ROOT_AOE_CLEAR = 12.0f;
constexpr uint32 SPELL_DISARM = 676;
constexpr uint32 SPELL_DEFENSIVE_STANCE = 71;
constexpr std::array<uint32, 4> STANCE_RAGE_SPELLS = {12678, 12295, 12676, 12677};
constexpr uint32 SPELL_DISMANTLE = 51722;
constexpr uint32 SPELL_PSYCHIC_HORROR = 64044;
constexpr uint32 SPELL_CHAMPION_DETERRENCE = 65871;
constexpr std::array<uint32, 6> FROST_NOVA_RANKS = {42917, 27088, 10230, 6131, 865, 122};
constexpr std::array<uint32, 8> ENTANGLING_ROOTS_RANKS = {53308, 26989, 9853, 9852, 5196, 5195, 1062, 339};
constexpr std::array<uint32, 4> HAMMER_OF_JUSTICE_RANKS = {10308, 5589, 5588, 853};
constexpr uint32 SPELL_RAID_REPENTANCE = 20066;
constexpr uint32 SPELL_BLIND = 2094;
constexpr uint32 SPELL_FREEZING_ARROW = 60192;
constexpr uint32 SPELL_FREEZING_ARROW_EFFECT = 60210;

bool IsEnhancement(uint32 entry)
{
    return entry == static_cast<uint32>(ToCFactionChampions::NPC_ALLIANCE_SHAMAN_ENHANCEMENT) ||
           entry == static_cast<uint32>(ToCFactionChampions::NPC_HORDE_SHAMAN_ENHANCEMENT);
}

bool IsTauren(uint32 entry)
{
    return entry == static_cast<uint32>(ToCFactionChampions::NPC_HORDE_WARRIOR) ||
           entry == static_cast<uint32>(ToCFactionChampions::NPC_HORDE_SHAMAN_ENHANCEMENT);
}

bool StanceAllows(Player* player, uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return info && info->CheckShapeshift(player->GetShapeshiftForm()) == SPELL_CAST_OK;
}

bool InSpellRange(Player* caster, Unit* target, uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && caster->IsWithinCombatRange(target, info->GetMaxRange(false, caster));
}

uint32 ReadyInRange(Player* caster, Unit* target, uint32 spellId)
{
    return SpellReady(caster, spellId) && InSpellRange(caster, target, spellId) ? spellId : 0;
}

uint32 PeelLanding(uint32 spellId) { return spellId == SPELL_FREEZING_ARROW ? SPELL_FREEZING_ARROW_EFFECT : spellId; }

bool PeelBreaks(uint32 spellId)
{
    SpellInfo const* landing = spellId ? sSpellMgr->GetSpellInfo(PeelLanding(spellId)) : nullptr;
    return landing && !landing->HasAura(SPELL_AURA_MOD_ROOT) && FactionChampionsBreaksOnDamage(landing->Id);
}

bool ClearOfOurHits(std::vector<Member> const& members, Unit* champion)
{
    for (Member const& member : members)
    {
        Player* player = member.player;
        if (player->GetVictim() == champion || player->GetTarget() == champion->GetGUID())
            return false;

        for (Unit* controlled : player->m_Controlled)
            if (controlled->IsAlive() && controlled->GetVictim() == champion)
                return false;
    }

    return !FactionChampionsCarriesGroupDot(champion);
}

bool DisarmedFor(Unit* champion)
{
    uint32 const entry = champion->GetEntry();
    if (IsEnhancement(entry))
        return champion->HasUnitFlag2(UNIT_FLAG2_DISARM_OFFHAND);

    if (IsHunter(entry))
        return champion->HasUnitFlag2(UNIT_FLAG2_DISARM_RANGED);

    return champion->HasUnitFlag(UNIT_FLAG_DISARMED);
}

int32 RageKeptOnStanceSwap(Player* warrior)
{
    int32 kept = 0;
    for (uint32 spellId : STANCE_RAGE_SPELLS)
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
        if (info && (warrior->HasSpell(spellId) || warrior->HasTalent(spellId, warrior->GetActiveSpec())))
            kept += warrior->CalculateSpellDamage(warrior, info, 0) * 10;
    }

    return kept;
}

bool StanceSwapFor(Player* warrior, uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info || !warrior->HasSpell(SPELL_DEFENSIVE_STANCE) ||
        warrior->GetSpellHistory()->HasCooldown(SPELL_DEFENSIVE_STANCE) ||
        warrior->GetSpellHistory()->HasGlobalCooldown(info) ||
        info->CheckShapeshift(FORM_DEFENSIVESTANCE) != SPELL_CAST_OK)
        return false;

    int32 const kept = std::min(static_cast<int32>(warrior->GetPower(POWER_RAGE)), RageKeptOnStanceSwap(warrior));
    return info->CalcPowerCost(warrior, info->GetSchoolMask()) <= kept;
}

uint32 ReadyDisarm(Player* peeler, Unit* champion, bool stanceSwap = false)
{
    bool const enhancement = IsEnhancement(champion->GetEntry());
    if (!peeler->IsWithinMeleeRange(champion) || DisarmedFor(champion))
        return 0;

    if (peeler->getClass() == CLASS_ROGUE)
        return SpellReady(peeler, SPELL_DISMANTLE) ? SPELL_DISMANTLE : 0;

    if (peeler->getClass() != CLASS_WARRIOR || enhancement || !SpellReady(peeler, SPELL_DISARM))
        return 0;

    return StanceAllows(peeler, SPELL_DISARM) || (stanceSwap && StanceSwapFor(peeler, SPELL_DISARM)) ? SPELL_DISARM
                                                                                                         : 0;
}

bool DisarmSwapWanted(std::vector<Member> const& members, Unit* killTarget)
{
    if (!killTarget || !IsHunter(killTarget->GetEntry()))
        return false;

    return std::none_of(members.begin(), members.end(),
                        [](Member const& member)
                        {
                            uint8 const cls = member.player->getClass();
                            return cls == CLASS_ROGUE || (cls == CLASS_WARRIOR && IsTankMember(member.player));
                        });
}

uint32 ReadyPeel(Player* peeler, Unit* champion, bool nearPackTank, bool danger, bool rangedDruid)
{
    switch (peeler->getClass())
    {
        case CLASS_PALADIN:
        {
            uint32 const rank = danger ? FirstKnownRank(peeler, HAMMER_OF_JUSTICE_RANKS) : 0;
            SpellInfo const* info = rank ? sSpellMgr->GetSpellInfo(rank) : nullptr;
            if (info && SpellReady(peeler, rank) && InSpellRange(peeler, champion, rank) &&
                champion->GetDiminishing(GetDiminishingReturnsGroupForSpell(info, false)) < DIMINISHING_LEVEL_3)
                return rank;

            return ReadyInRange(peeler, champion, SPELL_RAID_REPENTANCE);
        }
        case CLASS_WARRIOR:
            return ReadyDisarm(peeler, champion);
        case CLASS_ROGUE:
            if (uint32 const dismantle = ReadyDisarm(peeler, champion))
                return dismantle;

            return ReadyInRange(peeler, champion, SPELL_BLIND);
        case CLASS_HUNTER:
            return ReadyInRange(peeler, champion, SPELL_FREEZING_ARROW);
        case CLASS_WARLOCK:
            return ReadyInRange(peeler, champion, FirstKnownRank(peeler, DEATH_COIL_RANKS));
        case CLASS_MAGE:
        {
            uint32 const rank = FirstKnownRank(peeler, FROST_NOVA_RANKS);
            return !nearPackTank && peeler->GetExactDist2d(champion) <= FROST_NOVA_REACH && SpellReady(peeler, rank)
                       ? rank
                       : 0;
        }
        case CLASS_DRUID:
        {
            uint32 const rank = FirstKnownRank(peeler, ENTANGLING_ROOTS_RANKS);
            if (nearPackTank || PlayerbotAI::IsHeal(peeler) ||
                (PlayerbotAI::IsMelee(peeler) && !FactionChampionsCatCaster(peeler, rangedDruid, rank)))
                return 0;

            return SpellReady(peeler, rank) && InSpellRange(peeler, champion, rank) ? rank : 0;
        }
        case CLASS_PRIEST:
            return SpellReady(peeler, SPELL_PSYCHIC_HORROR) && InSpellRange(peeler, champion, SPELL_PSYCHIC_HORROR)
                       ? SPELL_PSYCHIC_HORROR
                       : 0;
        default:
            return 0;
    }
}

uint32 GroupUnitsWithin(std::vector<Member> const& members, Unit* centre, float radius)
{
    uint32 count = 0;
    for (Member const& member : members)
    {
        if (member.player->GetExactDist2d(centre) <= radius)
            ++count;

        Pet* pet = member.player->GetPet();
        if (pet && pet->IsAlive() && pet->GetExactDist2d(centre) <= radius)
            ++count;
    }

    return count;
}
}

void UpdatePeel(FactionChampionsDefenceState& state, PlayerbotAI* botAI, std::vector<Member> const& members,
                std::vector<Unit*> const& champions, Unit* killTarget)
{
    state.peels.clear();

    struct Needy
    {
        Unit* champion;
        bool danger;
        bool iced;
        bool hunter;
        bool warrior;
        bool healerVictim;
        float victimHealth;
    };

    Unit* const danger = FactionChampionsDangerTarget(botAI);
    std::vector<Needy> needy;
    for (Unit* champion : champions)
    {
        if (champion->HasUnitState(UNIT_STATE_LOST_CONTROL) ||
            std::find(state.guarded.begin(), state.guarded.end(), champion->GetGUID()) != state.guarded.end())
            continue;

        if (IsHunter(champion->GetEntry()))
        {
            if (!DisarmedFor(champion))
                needy.push_back({champion, false, false, true, false, false, 100.0f});

            continue;
        }

        if (!IsFactionChampionMelee(champion->GetEntry()) || champion->HasAuraType(SPELL_AURA_MOD_ROOT))
            continue;

        bool const iced = FactionChampionsIced(botAI, champion);
        if (iced && !IsTauren(champion->GetEntry()))
            continue;

        Unit* victim = champion->GetVictim();
        auto const member = victim ? FindMember(members, victim->GetGUID()) : members.end();
        bool const onRaid =
            member != members.end() && !IsTankMember(member->player) &&
            champion->GetExactDist2d(victim) <= FactionChampionsSwingReach(champion, victim) + PEEL_VICTIM_MARGIN;
        bool const warrior = IsWarrior(champion->GetEntry());
        bool const crowded =
            !iced && warrior && GroupUnitsWithin(members, champion, BLADESTORM_RADIUS) >= PEEL_BLADESTORM_UNITS;
        bool const isDanger = champion == danger && !champion->HasUnitFlag(UNIT_FLAG_DISARMED);
        if (!onRaid && !crowded && !isDanger)
            continue;

        needy.push_back({champion, isDanger, iced, false, warrior, onRaid && member->healer,
                         onRaid ? victim->GetHealthPct() : 100.0f});
    }

    std::sort(needy.begin(), needy.end(),
              [](Needy const& a, Needy const& b)
              {
                  if (a.hunter != b.hunter)
                      return b.hunter;

                  if (a.danger != b.danger)
                      return a.danger;

                  if (a.iced != b.iced)
                      return b.iced;

                  if (a.warrior != b.warrior)
                      return a.warrior;

                  if (a.healerVictim != b.healerVictim)
                      return a.healerVictim;

                  if (a.victimHealth != b.victimHealth)
                      return a.victimHealth < b.victimHealth;

                  return a.champion->GetGUID() < b.champion->GetGUID();
              });

    Position anchor;
    Position centre;
    std::vector<Player*> peelers;
    if (!needy.empty() && FactionChampionsPack(botAI, anchor, centre))
        for (Member const& member : members)
            if (member.player->GetGUID() != state.grip.dk && FreeToAct(member.player) &&
                GET_PLAYERBOT_AI(member.player) && !FactionChampionsHasCcDuty(botAI, member.player->GetGUID()))
                peelers.push_back(member.player);

    std::vector<bool> taken(peelers.size(), false);
    bool const rangedDruid = std::any_of(members.begin(), members.end(), [](Member const& member)
                                         { return FactionChampionsRangedDruid(member.player); });
    bool const disarmSwap = DisarmSwapWanted(members, killTarget);
    for (Needy const& entry : needy)
    {
        Unit* champion = entry.champion;
        bool const nearPackTank = std::any_of(members.begin(), members.end(),
                                              [champion](Member const& member)
                                              {
                                                  return FactionChampionsIsPackTank(member.player) &&
                                                         member.player->GetExactDist2d(champion) < ROOT_AOE_CLEAR;
                                              });

        bool const deterred = entry.hunter && champion->HasAura(SPELL_CHAMPION_DETERRENCE);
        std::vector<std::pair<float, size_t>> byDistance;
        for (size_t i = 0; i < peelers.size(); ++i)
            if (!taken[i])
                byDistance.push_back({peelers[i]->GetExactDist2d(champion), i});

        std::sort(byDistance.begin(), byDistance.end());
        for (auto const& nearest : byDistance)
        {
            size_t const i = nearest.second;
            Player* peeler = peelers[i];
            if (deterred && champion->HasInArc(static_cast<float>(M_PI), peeler))
                continue;

            uint32 const spellId =
                entry.iced || entry.hunter
                    ? ReadyDisarm(peeler, champion, entry.hunter && disarmSwap && champion == killTarget)
                    : ReadyPeel(peeler, champion, nearPackTank, entry.danger, rangedDruid);
            SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
            SpellInfo const* landing = spellId ? sSpellMgr->GetSpellInfo(PeelLanding(spellId)) : nullptr;
            if (!info || !landing || champion->IsImmunedToSpell(landing) || !peeler->IsWithinLOSInMap(champion))
                continue;

            if (PeelBreaks(spellId) && !ClearOfOurHits(members, champion))
                continue;

            DiminishingGroup const drGroup = GetDiminishingReturnsGroupForSpell(landing, false);
            if (drGroup != DIMINISHING_NONE && champion->GetDiminishing(drGroup) >= DIMINISHING_LEVEL_IMMUNE)
                continue;

            if (!state.guarded.empty() && info->IsAffectingArea())
                continue;

            state.peels[peeler->GetGUID()] = {champion->GetGUID(), spellId};
            taken[i] = true;
            break;
        }
    }
}

Unit* FactionChampionsPeelTarget(PlayerbotAI* botAI, uint32& spellId)
{
    FactionChampionsDefenceState const* state = DefenceOf(botAI);
    Unit* champion = state ? DutyTarget(state->peels, botAI->GetBot(), spellId) : nullptr;
    return champion && champion->IsAlive() ? champion : nullptr;
}

bool FactionChampionsBreakablePeelAt(PlayerbotAI* botAI, Unit* champion)
{
    FactionChampionsDefenceState const* state = champion ? DefenceOf(botAI) : nullptr;
    if (!state)
        return false;

    return std::any_of(state->peels.begin(), state->peels.end(),
                       [champion](auto const& peel)
                       { return peel.second.target == champion->GetGUID() && PeelBreaks(peel.second.spellId); });
}
}
