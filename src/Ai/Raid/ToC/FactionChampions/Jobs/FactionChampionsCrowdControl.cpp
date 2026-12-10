/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsCrowdControl.h"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include "Creature.h"
#include "FactionChampionsBallKite.h"
#include "FactionChampionsChain.h"
#include "FactionChampionsDefencePeel.h"
#include "FactionChampionsTargets.h"
#include "Map.h"
#include "Player.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCEncounterGate.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCFactionChampionsFight
{
namespace
{
constexpr int32 CC_MIN_HOLD_MS = 2500;
constexpr int32 CC_RECAST_LEAD_MS = 2000;
constexpr int32 CC_RECAST_SLACK_MS = 400;
constexpr uint32 CC_DUTY_MS = 3000;
constexpr uint32 CC_SETTLE_MS = 1500;

constexpr std::array<uint32, 4> POLYMORPH_RANKS = {12826, 12825, 12824, 118};
constexpr std::array<uint32, 3> FEAR_RANKS = {6215, 6213, 5782};
constexpr std::array<uint32, 2> BANISH_RANKS = {18647, 710};
constexpr uint32 SPELL_HEX_RANK = 51514;
constexpr uint32 SPELL_CAT_FORM = 768;
constexpr float CC_WALK_REACH = 15.0f;
constexpr uint32 CC_WALK_MS = 3000;
constexpr float CC_CHASED_RADIUS = 30.0f;

bool BreaksOnDamage(SpellInfo const* info)
{
    if (info->AuraInterruptFlags & AURA_INTERRUPT_FLAG_TAKE_DAMAGE)
        return true;

    if (!info->ProcFlags || info->HasAura(SPELL_AURA_PROC_TRIGGER_SPELL))
        return false;

    return info->HasAura(SPELL_AURA_MOD_CONFUSE) || info->HasAura(SPELL_AURA_MOD_FEAR) ||
           info->HasAura(SPELL_AURA_MOD_STUN) || info->HasAura(SPELL_AURA_MOD_ROOT) ||
           info->HasAura(SPELL_AURA_TRANSFORM);
}

bool AllDiminish(Unit const* unit)
{
    Creature const* creature = unit->ToCreature();
    return creature && creature->HasFlagsExtra(CREATURE_FLAG_EXTRA_ALL_DIMINISH);
}

int32 NextCcDurationMs(Unit* target, SpellInfo const* info)
{
    int32 duration = info->GetMaxDuration();
    DiminishingGroup const group = GetDiminishingReturnsGroupForSpell(info, false);
    if (duration < 0 || group == DIMINISHING_NONE)
        return duration;

    Unit const* owner = target->GetOwner();
    Unit const* drTarget = owner ? owner : target;

    int32 const limit = GetDiminishingReturnsLimitDuration(group, info);
    if (limit > 0 && duration > limit && (drTarget->IsPlayer() || AllDiminish(drTarget)))
        duration = limit;

    bool const likePlayer = drTarget->IsPlayer() || AllDiminish(target);
    DiminishingReturnsType const type = GetDiminishingReturnsGroupType(group);
    if (type != DRTYPE_ALL && !(type == DRTYPE_PLAYER && likePlayer))
        return duration;

    switch (target->GetDiminishing(group))
    {
        case DIMINISHING_LEVEL_2:
            return duration / 2;
        case DIMINISHING_LEVEL_3:
            return duration / 4;
        case DIMINISHING_LEVEL_IMMUNE:
            return 0;
        default:
            return duration;
    }
}

bool CanCast(Player* player, uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info || !player->HasSpell(spellId) || player->GetSpellHistory()->HasCooldown(spellId) ||
        info->PowerType >= static_cast<uint32>(MAX_POWERS))
        return false;

    return info->CalcPowerCost(player, info->GetSchoolMask()) <=
           static_cast<int32>(player->GetPower(Powers(info->PowerType)));
}

bool RangedDruid(Player* member)
{
    return member && member->getClass() == CLASS_DRUID && IsRaidDpsBot(member) && !PlayerbotAI::IsMelee(member) &&
           member->HasSpell(SPELL_CYCLONE);
}

bool CycloneBot(Player* member) { return RangedDruid(member) && GET_PLAYERBOT_AI(member); }

bool CatCaster(Player* member, bool rangedDruid, uint32 spellId)
{
    if (rangedDruid || !member || member->getClass() != CLASS_DRUID || !GET_PLAYERBOT_AI(member) ||
        !IsRaidDpsBot(member) || !PlayerbotAI::IsMelee(member) || !spellId || !member->HasSpell(spellId))
        return false;

    SpellInfo const* spell = sSpellMgr->GetSpellInfo(spellId);
    SpellInfo const* form = sSpellMgr->GetSpellInfo(SPELL_CAT_FORM);
    return spell && form &&
           spell->CalcPowerCost(member, spell->GetSchoolMask()) + form->CalcPowerCost(member, form->GetSchoolMask()) <=
               static_cast<int32>(member->GetPower(POWER_MANA));
}

std::vector<uint32> CcSpells(Player* member, Map* map, bool rangedDruid)
{
    std::vector<uint32> spells;
    if (!member || !member->IsInWorld() || !member->IsAlive() || member->FindMap() != map ||
        !GET_PLAYERBOT_AI(member) || !IsRaidDpsBot(member))
        return spells;

    auto const add = [&spells](uint32 spellId)
    {
        if (spellId)
            spells.push_back(spellId);
    };

    switch (member->getClass())
    {
        case CLASS_MAGE:
            add(FirstKnownRank(member, POLYMORPH_RANKS));
            break;
        case CLASS_WARLOCK:
            add(FirstKnownRank(member, BANISH_RANKS));
            add(FirstKnownRank(member, FEAR_RANKS));
            break;
        case CLASS_DRUID:
            if (CycloneBot(member) || CatCaster(member, rangedDruid, SPELL_CYCLONE))
                add(SPELL_CYCLONE);
            break;
        case CLASS_SHAMAN:
            if (member->HasSpell(SPELL_HEX_RANK))
                add(SPELL_HEX_RANK);
            break;
        default:
            break;
    }

    return spells;
}

bool IsCcSpell(SpellInfo const* info)
{
    return info->HasAura(SPELL_AURA_MOD_FEAR) || info->HasAura(SPELL_AURA_MOD_STUN) ||
           info->HasAura(SPELL_AURA_MOD_CONFUSE);
}

bool CastingCcAt(Player* member, ObjectGuid target, uint32 spellId = 0)
{
    Spell const* spell = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!spell || spell->m_targets.GetUnitTargetGUID() != target)
        return false;

    SpellInfo const* info = spell->GetSpellInfo();
    return spellId ? info->Id == spellId : IsCcSpell(info);
}

bool CarriesGroupDot(Unit* target)
{
    for (AuraType type : {SPELL_AURA_PERIODIC_DAMAGE, SPELL_AURA_PERIODIC_DAMAGE_PERCENT, SPELL_AURA_PERIODIC_LEECH})
    {
        for (AuraEffect const* effect : target->GetAuraEffectsByType(type))
        {
            Unit* caster = effect->GetCaster();
            if (caster && caster->GetCharmerOrOwnerPlayerOrPlayerItself())
                return true;
        }
    }

    return false;
}

bool CycloneStandUp(FactionChampionsState const& state, Player* member)
{
    return CycloneBot(member) && !state.outOnce.IsEmpty() && state.outOnce == state.killTarget &&
           BlobHealer(state);
}

bool ClearForBreakable(Unit* target, std::vector<Player*> const& members, std::vector<ObjectGuid> const& ccBots)
{
    for (Player* member : members)
    {
        for (Unit* controlled : member->m_Controlled)
            if (controlled->IsAlive() && controlled->GetVictim() == target)
                return false;

        if (std::find(ccBots.begin(), ccBots.end(), member->GetGUID()) != ccBots.end())
            continue;

        if (member->GetVictim() == target || member->GetTarget() == target->GetGUID())
            return false;
    }

    return !CarriesGroupDot(target);
}

std::vector<Champion const*> CcCandidates(FactionChampionsState const& state, ObjectGuid chainTarget)
{
    ObjectGuid const killGuid = state.killTarget;
    Champion const* kill = nullptr;
    for (Champion const& champion : state.champions)
        if (champion.guid == killGuid)
            kill = &champion;

    std::vector<Champion const*> candidates;
    for (Champion const& champion : state.champions)
        if (champion.inCombat && !champion.pulled && !champion.iced && champion.guid != killGuid &&
            champion.guid != state.suspended && champion.guid != state.skulled && champion.guid != chainTarget)
            candidates.push_back(&champion);

    ObjectGuid const danger = state.danger;
    auto const group = [danger](Champion const* champion)
    {
        if (champion->healer)
            return champion->covered ? 1 : 0;

        if (champion->guid == danger)
            return 2;

        if (champion->covered)
            return 5;

        return IsFactionChampionMelee(champion->entry) ? 4 : 3;
    };

    auto const fromKill = [kill](Champion const* champion)
    { return kill ? Dist2d(kill->x, kill->y, champion->x, champion->y) : 0.0f; };

    std::stable_sort(candidates.begin(), candidates.end(),
                     [&](Champion const* a, Champion const* b)
                     {
                         if (group(a) != group(b))
                             return group(a) < group(b);

                         return group(a) == 0 && fromKill(a) < fromKill(b);
                     });

    return candidates;
}

struct CcOption
{
    size_t caster;
    uint32 spellId;
    bool breaks;
    int32 holdMs;
    float distance;
    bool walk;
};

bool BetterCcOption(CcOption const& a, CcOption const& b)
{
    if (a.walk != b.walk)
        return !a.walk;

    if (a.breaks != b.breaks)
        return !a.breaks;

    if (a.holdMs != b.holdMs)
        return a.holdMs < 0 || (b.holdMs >= 0 && a.holdMs > b.holdMs);

    return a.distance < b.distance;
}

bool HoldsPastRecast(Aura const* aura, Player* caster, uint32 spellId)
{
    if (!aura)
        return false;

    if (aura->GetDuration() < 0)
        return true;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    int32 const castMs = info ? static_cast<int32>(info->CalcCastTime(caster)) : 0;
    return aura->GetDuration() > castMs + CC_RECAST_SLACK_MS;
}
}

uint32 PlayerCcAura(Unit* unit, int32* leftMs)
{
    uint32 spellId = 0;
    int32 longest = 0;
    for (AuraType type : {SPELL_AURA_MOD_FEAR, SPELL_AURA_MOD_STUN, SPELL_AURA_MOD_CONFUSE})
    {
        for (AuraEffect const* effect : unit->GetAuraEffectsByType(type))
        {
            if (!effect->GetCasterGUID().IsPlayer())
                continue;

            int32 const left = effect->GetBase()->GetDuration();
            if (!spellId || left < 0 || (longest >= 0 && left > longest))
            {
                spellId = effect->GetId();
                longest = left;
            }
        }
    }

    if (leftMs)
        *leftMs = longest;

    return spellId;
}

void UpdateCcDuties(FactionChampionsState& state, Player* bot, std::vector<Player*> const& members, uint32 now)
{
    Map* map = bot->FindMap();
    std::vector<std::pair<Player*, std::vector<uint32>>> casters;
    std::vector<ObjectGuid> ccBots;
    bool const rangedDruid = std::any_of(members.begin(), members.end(), RangedDruid);
    for (Player* member : members)
    {
        std::vector<uint32> spells = CcSpells(member, map, rangedDruid);
        if (spells.empty())
            continue;

        ccBots.push_back(member->GetGUID());
        casters.push_back({member, std::move(spells)});
    }

    std::sort(casters.begin(), casters.end(),
              [](auto const& a, auto const& b) { return a.first->GetGUID() < b.first->GetGUID(); });

    std::vector<Champion const*> const candidates = CcCandidates(state, FactionChampionsChainTarget(bot));
    auto const isCandidate = [&candidates](ObjectGuid guid)
    {
        return std::any_of(candidates.begin(), candidates.end(),
                           [guid](Champion const* champion) { return champion->guid == guid; });
    };

    auto const chased = [&state, bot](Player* member)
    {
        return std::any_of(state.champions.begin(), state.champions.end(),
                           [bot, member](Champion const& champion)
                           {
                               Creature* creature = champion.inCombat ? AliveCreature(bot, champion.guid) : nullptr;
                               return creature && FactionChampionsKitesFrom(member, creature) &&
                                      member->GetExactDist2d(creature) <= CC_CHASED_RADIUS;
                           });
    };

    std::vector<ObjectGuid> released;
    for (auto const& held : state.ccDuties)
    {
        ObjectGuid const ccBot = held.first;
        CcDuty const& duty = held.second;
        auto const caster = std::find_if(casters.begin(), casters.end(),
                                         [ccBot](auto const& entry) { return entry.first->GetGUID() == ccBot; });
        Creature* target = isCandidate(duty.target) ? AliveCreature(bot, duty.target) : nullptr;
        if (target && FactionChampionsChainGuarded(bot, target))
            target = nullptr;

        bool const casting = caster != casters.end() && CastingCcAt(caster->first, duty.target, duty.spellId);
        if (casting && !target)
            caster->first->InterruptNonMeleeSpells(false);

        bool keep = caster != casters.end() && target && InControl(caster->first) && !chased(caster->first);
        if (keep && !casting)
        {
            bool const landed = HoldsPastRecast(target->GetAura(duty.spellId, ccBot), caster->first, duty.spellId);
            keep = !landed && getMSTimeDiff(duty.sinceMs, now) < CC_DUTY_MS + (duty.walk ? CC_WALK_MS : 0);
        }

        if (!keep)
            released.push_back(ccBot);
    }

    for (ObjectGuid const& ccBot : released)
        state.ccDuties.erase(ccBot);

    if (getMSTimeDiff(state.liveSinceMs, now) < CC_SETTLE_MS)
        return;

    std::vector<bool> busy(casters.size(), false);
    for (size_t i = 0; i < casters.size(); ++i)
        busy[i] = state.ccDuties.count(casters[i].first->GetGUID()) > 0 || chased(casters[i].first);

    std::vector<std::vector<Champion const*>> tied(casters.size());
    for (size_t i = 0; i < casters.size(); ++i)
    {
        for (uint32 spellId : casters[i].second)
        {
            Champion const* holder = nullptr;
            for (Champion const& champion : state.champions)
            {
                Creature* creature = AliveCreature(bot, champion.guid);
                Aura const* aura = creature ? creature->GetAura(spellId, casters[i].first->GetGUID()) : nullptr;
                if (HoldsPastRecast(aura, casters[i].first, spellId))
                {
                    holder = &champion;
                    break;
                }
            }

            tied[i].push_back(holder);
        }
    }

    for (Champion const* champion : candidates)
    {
        if (std::all_of(busy.begin(), busy.end(), [](bool taken) { return taken; }))
            break;

        bool const covered = std::any_of(state.ccDuties.begin(), state.ccDuties.end(),
                                         [champion](auto const& held) { return held.second.target == champion->guid; });
        Creature* target = covered ? nullptr : AliveCreature(bot, champion->guid);
        if (!target || FactionChampionsChainGuarded(bot, target) || target->HasAura(SPELL_BLADESTORM))
            continue;

        int32 ccLeftMs = 0;
        if (PlayerCcAura(target, &ccLeftMs) && (ccLeftMs < 0 || ccLeftMs > CC_RECAST_LEAD_MS))
            continue;

        if (std::any_of(members.begin(), members.end(),
                        [champion](Player* member) { return CastingCcAt(member, champion->guid); }))
            continue;

        bool clearChecked = false;
        bool clear = false;
        std::vector<CcOption> options;
        for (size_t i = 0; i < casters.size(); ++i)
        {
            if (busy[i] || !InControl(casters[i].first))
                continue;

            Player* caster = casters[i].first;
            bool const standsForCyclone = CycloneStandUp(state, caster);
            for (size_t k = 0; k < casters[i].second.size(); ++k)
            {
                uint32 const spellId = casters[i].second[k];
                Champion const* holder = tied[i][k];
                if (holder && (holder->guid == champion->guid || !(champion->healer && !holder->healer)))
                    continue;

                SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
                if (!info || !CanCast(caster, spellId) || !info->CheckTargetCreatureType(target) ||
                    target->IsImmunedToSpell(info))
                    continue;

                float const range = info->GetMaxRange(false, caster);
                bool const walk = !caster->IsWithinCombatRange(target, range);
                if (walk && (standsForCyclone || !caster->IsWithinCombatRange(target, range + CC_WALK_REACH)))
                    continue;

                int32 const holdMs = NextCcDurationMs(target, info);
                if (holdMs >= 0 && holdMs <= CC_MIN_HOLD_MS)
                    continue;

                bool const breaks = BreaksOnDamage(info);
                if (breaks && !clearChecked)
                {
                    clear = ClearForBreakable(target, members, ccBots);
                    clearChecked = true;
                }

                if (breaks && !clear)
                    continue;

                options.push_back({i, spellId, breaks, holdMs, caster->GetExactDist(target), walk});
            }
        }

        std::sort(options.begin(), options.end(), BetterCcOption);
        for (CcOption const& option : options)
        {
            Player* caster = casters[option.caster].first;
            if (busy[option.caster] || (!option.walk && !caster->IsWithinLOSInMap(target)))
                continue;

            state.ccDuties[caster->GetGUID()] = {champion->guid, option.spellId, now, option.walk};
            busy[option.caster] = true;
            break;
        }
    }
}

Unit* FactionChampionsCcTarget(PlayerbotAI* botAI, uint32& spellId)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    if (!state || !state->live)
        return nullptr;

    Player* bot = botAI->GetBot();
    auto const duty = state->ccDuties.find(bot->GetGUID());
    if (duty == state->ccDuties.end())
        return nullptr;

    Creature* creature = AliveCreature(bot, duty->second.target);
    if (creature)
        spellId = duty->second.spellId;

    return creature;
}

bool FactionChampionsHasCcDuty(PlayerbotAI* botAI, ObjectGuid member)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return false;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    return state && state->live && state->ccDuties.count(member);
}

bool FactionChampionsCcProtected(PlayerbotAI* botAI, Unit* unit)
{
    if (!unit || !ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return false;

    FactionChampionsState const* state = ChampionsOf(botAI->GetBot());
    if (!state || !state->live)
        return false;

    for (auto const& held : state->ccDuties)
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(held.second.spellId);
        if (held.second.target == unit->GetGUID() && info && BreaksOnDamage(info))
            return true;
    }

    return FactionChampionsHeldByBreakableCc(unit) || FactionChampionsBreakablePeelAt(botAI, unit);
}

bool FactionChampionsHeldByBreakableCc(Unit* unit)
{
    SpellInfo const* aura = unit ? sSpellMgr->GetSpellInfo(PlayerCcAura(unit)) : nullptr;
    return aura && BreaksOnDamage(aura);
}

bool FactionChampionsBreaksOnDamage(uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && BreaksOnDamage(info);
}

bool FactionChampionsCarriesGroupDot(Unit* unit) { return unit && CarriesGroupDot(unit); }

bool FactionChampionsCycloneBot(Player* player) { return CycloneBot(player); }

bool FactionChampionsRangedDruid(Player* player) { return RangedDruid(player); }

bool FactionChampionsCatCaster(Player* player, bool rangedDruid, uint32 spellId)
{
    return CatCaster(player, rangedDruid, spellId);
}
}
