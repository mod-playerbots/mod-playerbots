/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "StatsCollector.h"
#include "DBCStores.h"
#include "ItemTemplate.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIAware.h"
#include "SharedDefines.h"
#include "SpellAuraDefines.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "TinkerDefines.h"
#include "Util.h"
#include <map>
#include <mutex>
#include <utility>

namespace
{
    struct RelicModAbility
    {
        uint32 spellId = 0;
        uint32 castTime = 0;
        uint32 cooldown = 0;
        uint32 duration = 0;
        uint32 tickInterval = 0;
        uint32 powerType = 0;
        uint32 requiredLevel = 0;
    };

    // Flat modifiers that target SPELLMOD_EFFECT1/2/3 can modify resources, shields or other
    // non-damage effects. Only value the ones that land on a damage or heal effect.
    bool IsDamageOrHealEffect(SpellEffectInfo const& effect)
    {
        switch (effect.Effect)
        {
            case SPELL_EFFECT_SCHOOL_DAMAGE:
            case SPELL_EFFECT_HEAL:
            case SPELL_EFFECT_HEAL_MAX_HEALTH:
            case SPELL_EFFECT_WEAPON_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
            case SPELL_EFFECT_WEAPON_PERCENT_DAMAGE:
            case SPELL_EFFECT_NORMALIZED_WEAPON_DMG:
                return true;
            case SPELL_EFFECT_APPLY_AURA:
                return effect.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE ||
                       effect.ApplyAuraName == SPELL_AURA_PERIODIC_HEAL;
            default:
                return false;
        }
    }

    bool IsDirectDamageEffect(SpellEffectInfo const& effect)
    {
        switch (effect.Effect)
        {
            case SPELL_EFFECT_SCHOOL_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE:
            case SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL:
            case SPELL_EFFECT_WEAPON_PERCENT_DAMAGE:
            case SPELL_EFFECT_NORMALIZED_WEAPON_DMG:
                return true;
            default:
                return false;
        }
    }

    bool HasPeriodicDamageOrHeal(SpellInfo const* spell)
    {
        for (uint8 e = 0; e < MAX_SPELL_EFFECTS; ++e)
        {
            SpellEffectInfo const& effect = spell->Effects[e];
            if (effect.Effect == SPELL_EFFECT_APPLY_AURA &&
                (effect.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE ||
                 effect.ApplyAuraName == SPELL_AURA_PERIODIC_HEAL))
                return true;
        }
        return false;
    }

    // A flat modifier only applies to the kind of ability its SpellModOp names. Without this
    // filter the highest-level spell sharing a mask bit can win (e.g. a seal over Judgement).
    bool AbilityMatchesModifier(SpellInfo const* ability, uint32 op, uint32 effectIndex)
    {
        switch (op)
        {
            case SPELLMOD_DAMAGE:
                for (uint8 e = 0; e < MAX_SPELL_EFFECTS; ++e)
                    if (IsDirectDamageEffect(ability->Effects[e]) || ability->Effects[e].Effect == SPELL_EFFECT_HEAL)
                        return true;
                return false;
            case SPELLMOD_DOT:
                return HasPeriodicDamageOrHeal(ability);
            case SPELLMOD_COST:
                return ability->PowerType == POWER_MANA;
            case SPELLMOD_EFFECT1:
            case SPELLMOD_EFFECT2:
            case SPELLMOD_EFFECT3:
                return effectIndex < MAX_SPELL_EFFECTS && IsDamageOrHealEffect(ability->Effects[effectIndex]);
            default:
                return true;
        }
    }

    // How often the ability can actually be used. A hard cooldown wins; otherwise resource
    // regeneration (or the GCD/cast time for free abilities) sets the floor. Without the
    // resource floor a no-cooldown instant is valued as if cast every 1.5 s.
    uint32 RelicCycleMs(RelicModAbility const& ability)
    {
        uint32 cycle = std::max(std::max(ability.cooldown, ability.duration), ability.castTime + 1500);
        if (ability.cooldown == 0)
        {
            switch (ability.powerType)
            {
                case POWER_RUNE:
                    cycle = std::max(cycle, 10000u);
                    break;
                case POWER_ENERGY:
                case POWER_FOCUS:
                case POWER_RAGE:
                case POWER_RUNIC_POWER:
                case POWER_MANA:
                    cycle = std::max(cycle, 5000u);
                    break;
                default:
                    break;
            }
        }
        return cycle ? cycle : 1500;
    }

    uint32 RelicModEffectIndex(uint32 op)
    {
        switch (op)
        {
            case SPELLMOD_EFFECT1:
                return 0;
            case SPELLMOD_EFFECT2:
                return 1;
            case SPELLMOD_EFFECT3:
                return 2;
            default:
                return MAX_SPELL_EFFECTS;
        }
    }

    // Cache of (relic spell id, family mask) -> every ability the flat modifier targets. The mask is
    // part of the key: one spell can carry several flat modifiers with different masks. A class mask
    // bit is often shared across the ranks of a spell, so all ranks are cached and the highest one
    // available to the bot is picked at lookup time.
    // Guarded by a mutex because the collector runs on several map threads in parallel (and the world
    // thread) and the cache is lazily written.
    std::mutex RelicAbilityCacheMutex;
    std::map<std::pair<uint32, flag96>, std::vector<RelicModAbility>> RelicAbilityCache;

    std::vector<RelicModAbility> ResolveRelicAbilities(SpellInfo const* relicSpell, flag96 mask)
    {
        auto const key = std::make_pair(relicSpell->Id, mask);
        {
            std::lock_guard<std::mutex> lock(RelicAbilityCacheMutex);
            auto it = RelicAbilityCache.find(key);
            if (it != RelicAbilityCache.end())
                return it->second;
        }

        std::vector<RelicModAbility> abilities;
        for (uint32 id = 1; id < sSpellMgr->GetSpellInfoStoreSize(); ++id)
        {
            SpellInfo const* si = sSpellMgr->GetSpellInfo(id);
            if (!si || si->SpellFamilyName != relicSpell->SpellFamilyName)
                continue;
            // A relic may target several abilities (e.g. a feral relic buffing Lacerate, Swipe,
            // Mangle and Shred); match any ability sharing a bit with the mask, not just a spell
            // carrying every mask bit.
            if (!(si->SpellFamilyFlags & mask).IsEqual())
            {
                RelicModAbility ability;
                ability.spellId = id;
                ability.castTime = si->CalcCastTime(nullptr);
                ability.cooldown = std::max(si->RecoveryTime, si->CategoryRecoveryTime);
                ability.duration = si->GetDuration() > 0 ? uint32(si->GetDuration()) : 0;
                ability.powerType = si->PowerType;
                // BaseLevel drives scaling; SpellLevel is the rank's learn level. Use the higher
                // one so a rank cannot be selected before the bot can learn it.
                ability.requiredLevel = std::max(si->BaseLevel, si->SpellLevel);
                for (uint8 e = 0; e < MAX_SPELL_EFFECTS; ++e)
                {
                    SpellEffectInfo const& effect = si->Effects[e];
                    if (effect.Effect == SPELL_EFFECT_APPLY_AURA &&
                        (effect.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE ||
                         effect.ApplyAuraName == SPELL_AURA_PERIODIC_HEAL))
                    {
                        ability.tickInterval = effect.Amplitude;
                        break;
                    }
                }
                abilities.push_back(ability);
            }
        }

        std::lock_guard<std::mutex> lock(RelicAbilityCacheMutex);
        auto result = RelicAbilityCache.emplace(key, std::move(abilities));
        return result.first->second;
    }

    // Highest-rank ability matching the relic's modifier and op that the bot can cast (<= its level).
    RelicModAbility ResolveRelicAbility(SpellInfo const* relicSpell, flag96 mask, int32 lvl, uint32 op)
    {
        uint32 const effectIndex = RelicModEffectIndex(op);
        RelicModAbility best;
        for (RelicModAbility const& ability : ResolveRelicAbilities(relicSpell, mask))
        {
            if (lvl > 0 && int32(ability.requiredLevel) > lvl)
                continue;

            SpellInfo const* abilityInfo = sSpellMgr->GetSpellInfo(ability.spellId);
            if (!abilityInfo || !AbilityMatchesModifier(abilityInfo, op, effectIndex))
                continue;

            if (!best.spellId || ability.requiredLevel > best.requiredLevel ||
                (ability.requiredLevel == best.requiredLevel && ability.spellId > best.spellId))
                best = ability;
        }
        return best;
    }
}

namespace
{
// The magic schools resistance is counted for: fire, nature, frost, shadow and arcane
constexpr uint32 MAGIC_RESISTANCE_SCHOOLS = MAX_SPELL_SCHOOL - SPELL_SCHOOL_FIRE;
constexpr uint32 DEFAULT_STACK_TRIGGER_CYCLE_MS = 1000;
}

StatsCollector::StatsCollector(CollectorType type, int32 cls, int32 lvl, Player* player)
    : type_(type), cls_(cls), lvl_(lvl), player_(player)
{
    Reset();
}

void StatsCollector::Reset()
{
    for (uint32 i = 0; i < STATS_TYPE_MAX; i++)
    {
        stats[i] = 0;
    }
}

void StatsCollector::CollectItemStats(ItemTemplate const* proto)
{
    // Heirlooms and other scaling items hold their real stats in DBC, keyed by wearer level (Player::_ApplyItemBonuses)
    ScalingStatDistributionEntry const* ssd =
        proto->ScalingStatDistribution ? sScalingStatDistributionStore.LookupEntry(proto->ScalingStatDistribution)
                                       : nullptr;

    uint32 ssdLevel = lvl_ > 0 ? uint32(lvl_) : 0;
    if (ssd && ssdLevel > ssd->MaxLevel)
        ssdLevel = ssd->MaxLevel;

    // Without a wearer level (lvl_ -1) a scaling item keeps its template values.
    ScalingStatValuesEntry const* ssv =
        proto->ScalingStatValue && ssdLevel ? sScalingStatValuesStore.LookupEntry(ssdLevel) : nullptr;

    CollectWeaponDamageStats(proto, ssv);
    CollectItemStatValues(proto, ssd, ssv);

    if (ssv)
    {
        if (uint32 spellBonus = ssv->getSpellBonus(proto->ScalingStatValue))
            CollectByItemStatType(ITEM_MOD_SPELL_POWER, spellBonus);
    }

    uint32 armor = proto->Armor;
    if (ssv)
    {
        // An ssv entry exists only for scaling items, so the scaled armor always replaces the template value.
        if (uint32 ssvArmor = ssv->getArmorMod(proto->ScalingStatValue))
            armor = ssvArmor;
    }

    stats[STATS_TYPE_ARMOR] += armor;
    stats[STATS_TYPE_BLOCK_VALUE] += proto->Block;
    for (uint8 j = 0; j < MAX_ITEM_PROTO_SPELLS; j++)
    {
        switch (proto->Spells[j].SpellTrigger)
        {
            case ITEM_SPELLTRIGGER_ON_USE:
                CollectSpellStats(proto->Spells[j].SpellId, 1.0f, Milliseconds(proto->Spells[j].SpellCooldown));
                break;
            case ITEM_SPELLTRIGGER_ON_EQUIP:
                CollectSpellStats(proto->Spells[j].SpellId, 1.0f, Milliseconds(0));
                break;
            case ITEM_SPELLTRIGGER_CHANCE_ON_HIT:
            {
                // The core fires weapon procs only for the active weapon slot: ranged procs for
                // RANGED_ATTACK, melee procs otherwise.
                if (type_ == CollectorType::RANGED && proto->Class == ITEM_CLASS_WEAPON && !proto->IsRangedWeapon())
                    break;

                // Weapon on-hit procs trigger on melee/ranged attacks, not spell casts, so only
                // value them for the collectors that can actually trigger them.
                if (type_ & (CollectorType::MELEE | CollectorType::RANGED))
                {
                    if (proto->Spells[j].SpellPPMRate > 0.01f)
                        CollectSpellStats(proto->Spells[j].SpellId, 1.0f, Milliseconds(static_cast<int>(60000 / proto->Spells[j].SpellPPMRate)));
                    else
                        CollectSpellStats(proto->Spells[j].SpellId, 1.0f, Milliseconds(static_cast<int>(60000 / 1.8f)));  // Default PPM = 1.8
                }
                break;
            }
            default:
                break;
        }
    }

    if (proto->socketBonus)
    {
        if (SpellItemEnchantmentEntry const* enchant = sSpellItemEnchantmentStore.LookupEntry(proto->socketBonus))
            CollectEnchantStats(enchant, 0, proto->Delay, proto->IsRangedWeapon());
    }
}

void StatsCollector::CollectWeaponDamageStats(ItemTemplate const* proto, ScalingStatValuesEntry const* ssv)
{
    if (!proto->IsWeapon() || proto->Delay == 0)
        return;

    int32 extraDps = ssv ? ssv->getDPSMod(proto->ScalingStatValue) : 0;
    float dps = 0.0f;

    for (uint8 i = 0; i < MAX_ITEM_PROTO_DAMAGES; ++i)
    {
        float minDamage = proto->Damage[i].DamageMin;
        float maxDamage = proto->Damage[i].DamageMax;

        // Scaling replaces the first damage entry: min 70% / max 130% of the scaled average, 80% / 120% two-hand.
        if (extraDps && i == 0)
        {
            float average = extraDps * proto->Delay / 1000.0f;
            float mod = ssv->IsTwoHand(proto->ScalingStatValue) ? 0.2f : 0.3f;

            minDamage = (1.0f - mod) * average;
            maxDamage = (1.0f + mod) * average;
        }

        dps += (minDamage + maxDamage) * 1000 / 2 / proto->Delay;
    }

    if (proto->IsRangedWeapon())
    {
        stats[STATS_TYPE_RANGED_DPS] += dps;
        return;
    }

    stats[STATS_TYPE_MELEE_DPS] += dps;
    // Feral forms convert weapon DPS into attack power, so treat it as attack power for Feral Druids.
    if (cls_ == CLASS_DRUID && (type_ & CollectorType::MELEE))
        stats[STATS_TYPE_ATTACK_POWER] += proto->getFeralBonus(extraDps);
}

void StatsCollector::CollectItemStatValues(ItemTemplate const* proto, ScalingStatDistributionEntry const* ssd,
                                           ScalingStatValuesEntry const* ssv)
{
    if (ssv)
    {
        // A scaling item draws its stats from the distribution entry alone; its template stats are ignored, as in core.
        if (!ssd)
            return;

        uint32 multiplier = ssv->getssdMultiplier(proto->ScalingStatValue);
        for (uint8 i = 0; i < MAX_ITEM_PROTO_STATS; ++i)
        {
            if (ssd->StatMod[i] < 0)
                continue;

            CollectByItemStatType(ssd->StatMod[i], int32(multiplier * ssd->Modifier[i] / 10000));
        }
        return;
    }

    for (uint32 i = 0; i < proto->StatsCount; ++i)
    {
        _ItemStat const& stat = proto->ItemStat[i];
        CollectByItemStatType(stat.ItemStatType, stat.ItemStatValue);
    }
}

void StatsCollector::CollectSpellStats(uint32 spellId, float multiplier, Milliseconds spellCooldown)
{
    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);

    if (!spellInfo)
        return;

    if (SpecialSpellFilter(spellId))
        return;

    // Form-restricted item auras (e.g., feral attack power, idol boosts) should be considered by Druids only.
    if (spellInfo->Stances && cls_ != CLASS_DRUID)
        return;

    SpellProcEntry const* eventEntry = sSpellMgr->GetSpellProcEntry(spellInfo->Id);

    Milliseconds triggerCooldown = eventEntry ? eventEntry->Cooldown : 0ms;

    bool canNextTrigger = true;

    uint32 procFlags;
    uint32 procChance;
    if (eventEntry && eventEntry->ProcFlags)
        procFlags = eventEntry->ProcFlags;
    else
        procFlags = spellInfo->ProcFlags;

    if (eventEntry && eventEntry->Chance)
        procChance = eventEntry->Chance;
    else
        procChance = spellInfo->ProcChance;
    bool lowChance = procChance <= 5;

    bool const procFlagsMatch = !procFlags || CanBeTriggeredByType(spellInfo, procFlags);
    if (lowChance || !procFlagsMatch)
        canNextTrigger = false;

    if (spellInfo->StackAmount)
    {
        // Heuristic multiplier for spell with stackAmount since high stackAmount may not be available
        if (spellInfo->StackAmount <= 1)
            multiplier *= spellInfo->StackAmount * 1;
        else if (spellInfo->StackAmount <= 5)
            multiplier *= 1 + (spellInfo->StackAmount - 1) * 0.75;
        else if (spellInfo->StackAmount <= 10)
            multiplier *= 4 + (spellInfo->StackAmount - 5) * 0.6;
        else if (spellInfo->StackAmount <= 20)
            multiplier *= 7 + (spellInfo->StackAmount - 10) * 0.4;
        else
            multiplier *= 11;
    }

    for (int i = 0; i < MAX_SPELL_EFFECTS; i++)
    {
        SpellEffectInfo const& effectInfo = spellInfo->Effects[i];
        if (!effectInfo.Effect)
            continue;
        switch (effectInfo.Effect)
        {
            case SPELL_EFFECT_APPLY_AURA:
            {
                if (spellInfo->SpellFamilyName && /*effectInfo.ApplyAuraName != SPELL_AURA_DUMMY &&*/
                    effectInfo.ApplyAuraName != SPELL_AURA_PROC_TRIGGER_SPELL)
                {
                    if (!CheckSpellValidation(spellInfo->SpellFamilyName, effectInfo.SpellClassMask))
                        return;

                    // Some dummy effects cannot be recognized, make some bonus to identify
                    stats[STATS_TYPE_BONUS] += 1;
                }

                // Skip harmful self-auras, but value offensive periodic damage (enemy DoTs),
                // which is stored as a negative spell.
                if (!spellInfo->IsPositive() && effectInfo.ApplyAuraName != SPELL_AURA_PERIODIC_DAMAGE)
                    break;

                float coverage;
                if (spellCooldown.count() <= 2000 || spellInfo->GetDuration() == -1)
                    coverage = 1.0f;
                else
                    coverage =
                        std::min(1.0f, (float)spellInfo->GetDuration() / (spellInfo->GetDuration() + spellCooldown.count()));

                // Do not store coverage in multiplier. Each aura effect must get the coverage one time only.
                HandleApplyAura(effectInfo, spellInfo, multiplier * coverage, canNextTrigger, triggerCooldown,
                                spellCooldown.count() <= 0);
                break;
            }
            case SPELL_EFFECT_HEAL:
            {
                // No known cycle (no-ICD proc / on-equip): fall back to a default 1.8 PPM interval.
                float normalizedCd = spellCooldown.count() == 0
                    ? 60000.0f / 1.8f / 1000
                    : std::max((float)spellCooldown.count() / 1000, 5.0f);
                int32 val = AverageValue(effectInfo, spellInfo);
                float transfer_multiplier = 1;
                stats[STATS_TYPE_HEAL_POWER] += (float)val / normalizedCd * multiplier * transfer_multiplier;
                break;
            }
            case SPELL_EFFECT_ENERGIZE:
            {
                if (effectInfo.MiscValue != POWER_MANA)
                    break;
                // No known cycle (no-ICD proc / on-equip): fall back to a default 1.8 PPM interval.
                float normalizedCd = spellCooldown.count() == 0
                    ? 60000.0f / 1.8f / 1000
                    : std::max((float)spellCooldown.count() / 1000, 5.0f);
                int32 val = AverageValue(effectInfo, spellInfo);
                float transfer_multiplier = 0.2;
                stats[STATS_TYPE_MANA_REGENERATION] += (float)val / normalizedCd * multiplier * transfer_multiplier;
                break;
            }
            case SPELL_EFFECT_SCHOOL_DAMAGE:
            {
                // No known cycle (no-ICD proc / on-equip): fall back to a default 1.8 PPM interval.
                float normalizedCd = spellCooldown.count() == 0
                    ? 60000.0f / 1.8f / 1000
                    : std::max((float)spellCooldown.count() / 1000, 5.0f);
                int32 val = AverageValue(effectInfo, spellInfo);
                if (type_ & (CollectorType::MELEE | CollectorType::RANGED))
                {
                    // 14 AP = 1 DPS: convert the per-second damage into attack power.
                    float transfer_multiplier = 14;
                    stats[STATS_TYPE_ATTACK_POWER] += (float)val / normalizedCd * multiplier * transfer_multiplier;
                }
                else if (type_ & CollectorType::SPELL_DMG)
                {
                    float transfer_multiplier = 0.5;
                    stats[STATS_TYPE_SPELL_POWER] += (float)val / normalizedCd * multiplier * transfer_multiplier;
                }
                break;
            }
            default:
                break;
        }
    }
}

void StatsCollector::CollectEnchantStats(SpellItemEnchantmentEntry const* enchant, uint32 default_enchant_amount,
                                          uint32 weaponDelay, bool isRanged)
{
    for (int s = 0; s < MAX_SPELL_ITEM_ENCHANTMENT_EFFECTS; ++s)
    {
        uint32 enchant_display_type = enchant->type[s];
        uint32 enchant_amount = enchant->amount[s];
        uint32 enchant_spell_id = enchant->spellid[s];

        if (SpecialEnchantFilter(enchant_spell_id))
            continue;

        switch (enchant_display_type)
        {
            case ITEM_ENCHANTMENT_TYPE_COMBAT_SPELL:
            {
                if (type_ & CollectorType::MELEE)
                    CollectSpellStats(enchant_spell_id, 0.25f);
                break;
            }
            case ITEM_ENCHANTMENT_TYPE_DAMAGE:
            {
                // Flat weapon-damage enchant is per swing; convert to DPS using the weapon delay.
                if (!weaponDelay)
                    break;

                float const dps = enchant_amount * 1000.0f / weaponDelay;
                if (isRanged)
                {
                    if (type_ & CollectorType::RANGED)
                        stats[STATS_TYPE_RANGED_DPS] += dps;
                }
                else if (type_ & CollectorType::MELEE)
                    stats[STATS_TYPE_MELEE_DPS] += dps;
                break;
            }
            case ITEM_ENCHANTMENT_TYPE_EQUIP_SPELL:
            {
                CollectSpellStats(enchant_spell_id, 1.0f);
                break;
            }
            case ITEM_ENCHANTMENT_TYPE_USE_SPELL:
            {
                // Score only the tinker that UseTinkerAction uses. The others would do nothing for the bot.
                SpellInfo const* tinker = sSpellMgr->GetSpellInfo(enchant_spell_id);
                if (tinker && enchant_spell_id == SPELL_HYPERSPEED_ACCELERATION)
                    CollectSpellStats(enchant_spell_id, 1.0f, Milliseconds(tinker->RecoveryTime));
                break;
            }
            case ITEM_ENCHANTMENT_TYPE_STAT:
            {
                // for item random suffix
                if (!enchant_amount)
                    enchant_amount = default_enchant_amount;

                if (!enchant_amount)
                {
                    break;
                }
                CollectByItemStatType(enchant_spell_id, enchant_amount);
                break;
            }
            case ITEM_ENCHANTMENT_TYPE_RESISTANCE:
            {
                // for item random suffix
                if (!enchant_amount)
                    enchant_amount = default_enchant_amount;

                // spellid holds the school; school 0 is armor (e.g. Enchant Cloak - Superior Defense)
                if (enchant_spell_id == SPELL_SCHOOL_NORMAL)
                    stats[STATS_TYPE_ARMOR] += enchant_amount;
                else if (enchant_spell_id < MAX_SPELL_SCHOOL)
                    CollectMagicResistance(1 << enchant_spell_id, enchant_amount);
                break;
            }
            default:
                break;
        }
    }
}

// This function uses the class to select the buff. The core script compares STR with AGI.
static bool UsesStrengthProcBuff(uint32 cls)
{
    return cls == CLASS_WARRIOR || cls == CLASS_PALADIN || cls == CLASS_DEATH_KNIGHT;
}

constexpr uint32 ScriptedProcClassMask(uint32 cls) { return cls >= 1 && cls <= 32 ? (1u << (cls - 1)) : 0; }

// Proc buffs that a core script casts (the DBC TriggerSpell is 0). The scripts that select the buff
// from the current stats stay in SpecialSpellFilter.
struct ScriptedProcValue
{
    uint32 procSpellId;
    uint32 buffSpellId;     // 0 = use directStat and directValue
    uint32 classMask;       // 0 = all classes
    CollectorType role;     // 0 = all roles
    float multiplier;       // proc chance or uptime
    StatsType directStat = STATS_TYPE_MAX;
    float directValue = 0.0f;
};

constexpr ScriptedProcValue SCRIPTED_PROC_VALUES[] = {
    // Idol of Mutilation: Agile in cat form, Evasion in bear form, 70% proc chance.
    {67353, 67355, ScriptedProcClassMask(CLASS_DRUID), CollectorType::MELEE_DMG, 0.7f},
    {67353, 67354, ScriptedProcClassMask(CLASS_DRUID), CollectorType::MELEE_TANK, 0.7f},
    // Shadowmourne: Soul Fragment uses the stack heuristic. Chaos Bane has approximately 40% uptime.
    {71903, 71905, 0, CollectorType(0), 1.0f},
    {71903, 73422, 0, CollectorType(0), 0.4f},
    // Val'anyr: a 10% proc on heal gives an absorb shield. This row values it as +100 heal power.
    {64415, 0, 0, CollectorType::SPELL_HEAL, 1.0f, STATS_TYPE_HEAL_POWER, 100.0f},
};

void StatsCollector::CollectScriptedProcBuff(uint32 procSpellId, uint32 buffSpellId, float multiplier)
{
    Milliseconds icd = 0ms;
    if (SpellProcEntry const* entry = sSpellMgr->GetSpellProcEntry(procSpellId))
        icd = entry->Cooldown;
    CollectSpellStats(buffSpellId, multiplier, icd);
}

bool StatsCollector::ApplyScriptedProcValues(uint32 spellId)
{
    bool applied = false;
    for (ScriptedProcValue const& entry : SCRIPTED_PROC_VALUES)
    {
        if (entry.procSpellId != spellId || (entry.classMask && !(entry.classMask & ScriptedProcClassMask(cls_))) ||
            (entry.role && !(type_ & entry.role)))
            continue;

        if (entry.buffSpellId)
            CollectScriptedProcBuff(entry.procSpellId, entry.buffSpellId, entry.multiplier);
        else
            stats[entry.directStat] += entry.directValue * entry.multiplier;
        applied = true;
    }
    return applied;
}

void StatsCollector::CollectStackTriggerProc(uint32 procSpellId, uint32 triggerSpellId)
{
    // Only direct spell crits add a stack. The cycle below assumes one per cooldown, which only casters approach.
    if (!(type_ & CollectorType::SPELL_DMG))
        return;

    SpellInfo const* procInfo = sSpellMgr->GetSpellInfo(procSpellId);
    if (!procInfo)
        return;

    Milliseconds icd = 0ms;
    if (SpellProcEntry const* entry = sSpellMgr->GetSpellProcEntry(procSpellId))
        icd = entry->Cooldown;

    // The amount of the proc aura is the number of stacks that the trigger spell needs.
    uint32 stacks = uint32(std::max(AverageValue(procInfo->Effects[0], procInfo), 1.0f));
    Milliseconds cycle = icd * stacks;
    if (cycle <= 0ms)
        cycle = Milliseconds(DEFAULT_STACK_TRIGGER_CYCLE_MS);

    CollectSpellStats(triggerSpellId, 1.0f, cycle);
}

/// @todo Special case for some spell that hard to calculate, like trinket, relic, etc.
bool StatsCollector::SpecialSpellFilter(uint32 spellId)
{
    if (ApplyScriptedProcValues(spellId))
        return true;

    // trinket
    switch (spellId)
    {
        case 60764:  // Totem of Splintering: enhancement shaman relic (dummy aura). It has no value for casters.
            if (type_ & (CollectorType::SPELL))
                return true;
            break;
        case 27521:  // Insightful Earthstorm Diamond: 5% mana proc. The collector ignores a proc with this low chance.
            stats[STATS_TYPE_MANA_REGENERATION] += 20;
            return true;
        case 55381:  // Insightful Earthsiege Diamond: 5% mana proc. The collector ignores a proc with this low chance.
            stats[STATS_TYPE_MANA_REGENERATION] += 40;
            return true;
        case 39442:  // Darkmoon Card: Wrath
            if (!(type_ & CollectorType::SPELL_HEAL))
                stats[STATS_TYPE_CRIT] += 50;
            return true;
        case 59620:  // Berserking weapon enchant
            if (type_ & CollectorType::MELEE)
                stats[STATS_TYPE_ATTACK_POWER] += 120;
            return true;
        case 67702:  // Death's Verdict (normal): +450 STR or AGI (67708/67703)
            CollectScriptedProcBuff(67702, UsesStrengthProcBuff(cls_) ? 67708 : 67703);
            return true;
        case 67771:  // Death's Verdict (heroic): +510 STR or AGI (67773/67772)
            CollectScriptedProcBuff(67771, UsesStrengthProcBuff(cls_) ? 67773 : 67772);
            return true;
        case 71406:  // Tiny Abomination in a Jar: the mote attack has no DBC value. This case uses an approximate AP.
            if (cls_ == CLASS_PALADIN)
                stats[STATS_TYPE_ATTACK_POWER] += 700;
            else
                stats[STATS_TYPE_ATTACK_POWER] += 500;
            return true;
        case 71545:  // Tiny Abomination in a Jar (heroic)
            if (cls_ == CLASS_PALADIN)
                stats[STATS_TYPE_ATTACK_POWER] += 800;
            else
                stats[STATS_TYPE_ATTACK_POWER] += 600;
            return true;
        case 67712:  // Reign of the Dead (normal): the motes cast Pillar of Flame
            CollectStackTriggerProc(67712, 67714);
            return true;
        case 67758:  // Reign of the Dead (heroic)
            CollectStackTriggerProc(67758, 67760);
            return true;
        case 57345:  // Darkmoon Card: Greatness: the buff increases the highest of STR/AGI/INT/SPI
        {
            uint32 buff = 60234;
            if (player_)
            {
                float best = player_->GetStat(STAT_STRENGTH);
                buff = 60229;
                if (player_->GetStat(STAT_AGILITY) > best)
                {
                    best = player_->GetStat(STAT_AGILITY);
                    buff = 60233;
                }
                if (player_->GetStat(STAT_INTELLECT) > best)
                {
                    best = player_->GetStat(STAT_INTELLECT);
                    buff = 60234;
                }
                if (player_->GetStat(STAT_SPIRIT) > best)
                    buff = 60235;
            }
            else
            {
                buff = UsesStrengthProcBuff(cls_) ? 60229 : 60233;
                if (type_ & CollectorType::SPELL)
                    buff = 60234;
            }
            CollectScriptedProcBuff(57345, buff);
            return true;
        }
        case 71519:  // Deathbringer's Will (normal): a random buff from a class pool. The value is the pool average.
        case 71562:  // Deathbringer's Will (heroic)
        {
            bool heroic = spellId == 71562;
            uint32 str   = heroic ? 71561 : 71484;  // Strength of the Taunka
            uint32 agi   = heroic ? 71556 : 71485;  // Agility of the Vrykul
            uint32 power = heroic ? 71558 : 71486;  // Power of the Taunka (AP)
            uint32 aim   = heroic ? 71559 : 71491;  // Aim of the Iron Dwarves (crit)
            uint32 speed = heroic ? 71560 : 71492;  // Speed of the Vrykul (haste)

            auto addPool = [&](uint32 a, uint32 b, uint32 c)
            {
                CollectScriptedProcBuff(spellId, a, 1.0f / 3.0f);
                CollectScriptedProcBuff(spellId, b, 1.0f / 3.0f);
                CollectScriptedProcBuff(spellId, c, 1.0f / 3.0f);
            };
            switch (cls_)
            {
                case CLASS_WARRIOR:
                case CLASS_PALADIN:
                case CLASS_DEATH_KNIGHT:
                    addPool(str, aim, speed);
                    break;
                case CLASS_HUNTER:
                    addPool(agi, aim, power);
                    break;
                case CLASS_ROGUE:
                case CLASS_SHAMAN:
                    addPool(agi, speed, power);
                    break;
                case CLASS_DRUID:
                    // The proc occurs only on physical attacks. Balance and restoration druids cannot cause it.
                    if (type_ & CollectorType::MELEE)
                        addPool(str, agi, speed);
                    break;
                default:
                    break;  // priest/mage/warlock: the script does not cast a buff
            }
            return true;
        }
        case 71602:  // Dislodged Foreign Object
            /// @todo The item can be triggered by heal spell, which mismatch with it's description
            /// Noticing that heroic item can not be triggered, probably a bug to report to AC
            if (type_ & CollectorType::SPELL_HEAL)
                return true;
            break;
        default:
            break;
    }
    // switch (spellId)
    // {
    //     case 50457: // Idol of the Lunar Eclipse
    //         stats[STATS_TYPE_CRIT] += 150;
    //         return true;
    //     default:
    //         break;
    // }
    return false;
}

bool StatsCollector::SpecialEnchantFilter(uint32 enchantSpellId)
{
    switch (enchantSpellId)
    {
        case 64440:
            if (type_ & CollectorType::MELEE)
            {
                stats[STATS_TYPE_PARRY] += 50;
            }
            return true;
        case 53365:  // Rune of the Fallen Crusader
            if (type_ & CollectorType::MELEE)
            {
                stats[STATS_TYPE_STRENGTH] += 75;
            }
            return true;
        case 62157:  // Rune of the Stoneskin Gargoyle
            if (type_ & CollectorType::MELEE)
            {
                stats[STATS_TYPE_DEFENSE] += 25;
                stats[STATS_TYPE_STAMINA] += 50;
            }
            return true;
        case 64571:  // Blood draining
            if (type_ & CollectorType::MELEE)
            {
                stats[STATS_TYPE_STAMINA] += 50;
            }
            return true;
        default:
            break;
    }
    return false;
}

bool StatsCollector::CanBeTriggeredByType(SpellInfo const* spellInfo, uint32 procFlags, bool strict)
{
    SpellProcEntry const* eventEntry = sSpellMgr->GetSpellProcEntry(spellInfo->Id);
    uint32 spellFamilyName = 0;
    if (eventEntry)
    {
        spellFamilyName = eventEntry->SpellFamilyName;
        flag96 spellFamilyMask = eventEntry->SpellFamilyMask;
        if (spellFamilyName != 0)
        {
            if (!CheckSpellValidation(spellFamilyName, spellFamilyMask, strict))
                return false;
        }
    }

    uint32 triggerMask = TAKEN_HIT_PROC_FLAG_MASK;  // Generic trigger mask
    switch (type_)
    {
        case CollectorType::MELEE_DMG:
        {
            triggerMask |= MELEE_PROC_FLAG_MASK;
            triggerMask |= SPELL_PROC_FLAG_MASK;
            triggerMask |= PROC_FLAG_DONE_PERIODIC;
            if (procFlags & triggerMask)
                return true;
            break;
        }
        case CollectorType::MELEE_TANK:
        {
            triggerMask |= MELEE_PROC_FLAG_MASK;
            triggerMask |= SPELL_PROC_FLAG_MASK;
            triggerMask |= PERIODIC_PROC_FLAG_MASK;
            if (procFlags & triggerMask)
                return true;
            break;
        }
        case CollectorType::RANGED:
        {
            triggerMask |= RANGED_PROC_FLAG_MASK;
            triggerMask |= SPELL_PROC_FLAG_MASK;
            triggerMask |= PROC_FLAG_DONE_PERIODIC;
            if (procFlags & triggerMask)
                return true;
            break;
        }
        case CollectorType::SPELL_DMG:
        {
            triggerMask |= SPELL_PROC_FLAG_MASK;
            triggerMask |= PROC_FLAG_DONE_PERIODIC;
            // Healing spell cannot trigger
            triggerMask &= ~PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_POS;
            triggerMask &= ~PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS;
            if (procFlags & triggerMask)
                return true;
            break;
        }
        case CollectorType::SPELL_HEAL:
        {
            triggerMask |= SPELL_PROC_FLAG_MASK;
            triggerMask |= PROC_FLAG_DONE_PERIODIC;
            // Dmg spell should not trigger
            triggerMask &= ~PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG;
            triggerMask &= ~PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG;
            if (!spellFamilyName)
                triggerMask &=
                    ~PROC_FLAG_DONE_PERIODIC;  // spellFamilyName = 0 and PROC_FLAG_DONE_PERIODIC -> it is a dmg spell
            if (procFlags & triggerMask)
                return true;
            break;
        }
        default:
            break;
    }
    return false;
}

void StatsCollector::CollectByItemStatType(uint32 itemStatType, int32 val)
{
    switch (itemStatType)
    {
        case ITEM_MOD_MANA:
            stats[STATS_TYPE_MANA_REGENERATION] += (float)val / 10;
            break;
        case ITEM_MOD_HEALTH:
            stats[STATS_TYPE_STAMINA] += (float)val / 15;
            break;
        case ITEM_MOD_AGILITY:
            stats[STATS_TYPE_AGILITY] += val;
            break;
        case ITEM_MOD_STRENGTH:
            stats[STATS_TYPE_STRENGTH] += val;
            break;
        case ITEM_MOD_INTELLECT:
            stats[STATS_TYPE_INTELLECT] += val;
            break;
        case ITEM_MOD_SPIRIT:
            stats[STATS_TYPE_SPIRIT] += val;
            break;
        case ITEM_MOD_STAMINA:
            stats[STATS_TYPE_STAMINA] += val;
            break;
        case ITEM_MOD_DEFENSE_SKILL_RATING:
            stats[STATS_TYPE_DEFENSE] += val;
            break;
        case ITEM_MOD_DODGE_RATING:
            stats[STATS_TYPE_DODGE] += val;
            break;
        case ITEM_MOD_PARRY_RATING:
            stats[STATS_TYPE_PARRY] += val;
            break;
        case ITEM_MOD_BLOCK_RATING:
            stats[STATS_TYPE_BLOCK_RATING] += val;
            break;
        case ITEM_MOD_HIT_MELEE_RATING:
            if (type_ & CollectorType::MELEE)
                stats[STATS_TYPE_HIT] += val;
            break;
        case ITEM_MOD_HIT_RANGED_RATING:
            if (type_ & CollectorType::RANGED)
                stats[STATS_TYPE_HIT] += val;
            break;
        case ITEM_MOD_HIT_SPELL_RATING:
            if (type_ & CollectorType::SPELL)
                stats[STATS_TYPE_HIT] += val;
            break;
        case ITEM_MOD_CRIT_MELEE_RATING:
            if (type_ & CollectorType::MELEE)
                stats[STATS_TYPE_CRIT] += val;
            break;
        case ITEM_MOD_CRIT_RANGED_RATING:
            if (type_ & CollectorType::RANGED)
                stats[STATS_TYPE_CRIT] += val;
            break;
        case ITEM_MOD_CRIT_SPELL_RATING:
            if (type_ & CollectorType::SPELL)
                stats[STATS_TYPE_CRIT] += val;
            break;
        case ITEM_MOD_HASTE_MELEE_RATING:
            if (type_ & CollectorType::MELEE)
                stats[STATS_TYPE_HASTE] += val;
            break;
        case ITEM_MOD_HASTE_RANGED_RATING:
            if (type_ & CollectorType::RANGED)
                stats[STATS_TYPE_HASTE] += val;
            break;
        case ITEM_MOD_HASTE_SPELL_RATING:
            if (type_ & CollectorType::SPELL)
                stats[STATS_TYPE_HASTE] += val;
            break;
        case ITEM_MOD_HIT_RATING:
            stats[STATS_TYPE_HIT] += val;
            break;
        case ITEM_MOD_CRIT_RATING:
            stats[STATS_TYPE_CRIT] += val;
            break;
        case ITEM_MOD_RESILIENCE_RATING:
            stats[STATS_TYPE_RESILIENCE] += val;
            break;
        case ITEM_MOD_HASTE_RATING:
            stats[STATS_TYPE_HASTE] += val;
            break;
        case ITEM_MOD_EXPERTISE_RATING:
            stats[STATS_TYPE_EXPERTISE] += val;
            break;
        case ITEM_MOD_ATTACK_POWER:
            stats[STATS_TYPE_ATTACK_POWER] += val;
            break;
        case ITEM_MOD_RANGED_ATTACK_POWER:
            if (type_ == CollectorType::RANGED)
                stats[STATS_TYPE_ATTACK_POWER] += val;
            break;
        case ITEM_MOD_MANA_REGENERATION:
            stats[STATS_TYPE_MANA_REGENERATION] += val;
            break;
        case ITEM_MOD_ARMOR_PENETRATION_RATING:
            stats[STATS_TYPE_ARMOR_PENETRATION] += val;
            break;
        case ITEM_MOD_SPELL_POWER:
            stats[STATS_TYPE_SPELL_POWER] += val;
            stats[STATS_TYPE_HEAL_POWER] += val;
            break;
        case ITEM_MOD_HEALTH_REGEN:
            stats[STATS_TYPE_HEALTH_REGENERATION] += val;
            break;
        case ITEM_MOD_SPELL_PENETRATION:
            stats[STATS_TYPE_SPELL_PENETRATION] += val;
            break;
        case ITEM_MOD_BLOCK_VALUE:
            stats[STATS_TYPE_BLOCK_VALUE] += val;
            break;
        case ITEM_MOD_SPELL_HEALING_DONE:  // deprecated
        case ITEM_MOD_SPELL_DAMAGE_DONE:   // deprecated
        default:
            break;
    }
}

void StatsCollector::CollectMagicResistance(uint32 schoolMask, float val)
{
    // Counted as resistance to all five magic schools, so +15 Fire Resistance is worth +3. Holy resistance is left
    // out: almost nothing deals holy damage to players.
    uint32 schools = 0;
    for (uint32 school = SPELL_SCHOOL_FIRE; school < MAX_SPELL_SCHOOL; ++school)
    {
        if (schoolMask & (1 << school))
            ++schools;
    }

    stats[STATS_TYPE_RESISTANCE] += val * schools / MAGIC_RESISTANCE_SCHOOLS;
}

void StatsCollector::HandleApplyAura(SpellEffectInfo const& effectInfo, SpellInfo const* spellInfo, float multiplier,
                                     bool canNextTrigger, Milliseconds triggerCooldown, bool permanent)
{
    if (effectInfo.Effect != SPELL_EFFECT_APPLY_AURA)
        return;

    int32 val = AverageValue(effectInfo, spellInfo);

    switch (effectInfo.ApplyAuraName)
    {
        case SPELL_AURA_MOD_DAMAGE_DONE:
        {
            int32 schoolType = effectInfo.MiscValue;
            if (schoolType & SPELL_SCHOOL_MASK_NORMAL)
                stats[STATS_TYPE_ATTACK_POWER] += val * multiplier;
            if ((schoolType & SPELL_SCHOOL_MASK_MAGIC) == SPELL_SCHOOL_MASK_MAGIC)
                stats[STATS_TYPE_SPELL_POWER] += val * multiplier;
            break;
        }
        case SPELL_AURA_ADD_FLAT_MODIFIER:
        {
            // Relic flat modifier: value applied per cast of the ability identified by
            // SpellFamilyName + SpellClassMask. MiscValue is the SpellModOp.
            uint32 op = effectInfo.MiscValue;
            if (op != SPELLMOD_DAMAGE && op != SPELLMOD_EFFECT1 && op != SPELLMOD_EFFECT2 && op != SPELLMOD_EFFECT3 &&
                op != SPELLMOD_DOT && op != SPELLMOD_COST)
                break;

            if (!spellInfo)
                break;

            RelicModAbility ability = ResolveRelicAbility(spellInfo, effectInfo.SpellClassMask, lvl_, op);
            if (!ability.spellId)
                break;

            uint32 const cycle = RelicCycleMs(ability);

            float perSecond = (op == SPELLMOD_COST ? -val : val) * 1000.0f / cycle * multiplier;

            // SPELLMOD_DOT adds the flat value to every tick, not once per application.
            if (op == SPELLMOD_DOT && ability.tickInterval && ability.duration)
                perSecond *= float(ability.duration) / float(ability.tickInterval);

            if (op == SPELLMOD_COST)
                stats[STATS_TYPE_MANA_REGENERATION] += perSecond;
            else if (type_ & CollectorType::SPELL_HEAL)
                stats[STATS_TYPE_HEAL_POWER] += perSecond;
            else if (type_ & CollectorType::SPELL_DMG)
                stats[STATS_TYPE_SPELL_POWER] += perSecond;
            else
                stats[STATS_TYPE_ATTACK_POWER] += perSecond * 14.0f;  // 14 AP = 1 DPS
            break;
        }
        case SPELL_AURA_MOD_HEALING_DONE:
            stats[STATS_TYPE_HEAL_POWER] += val * multiplier;
            break;
        case SPELL_AURA_PERIODIC_DAMAGE:
        {
            // Self-damage auras (e.g. Circle of Flame) must not score as attack/spell power.
            if (effectInfo.TargetA.GetTarget() == TARGET_UNIT_CASTER)
                break;

            // Value is damage per tick; Amplitude is the tick interval in ms.
            float perSecond = effectInfo.Amplitude ? (val * 1000.0f / effectInfo.Amplitude) : val;
            if (type_ & (CollectorType::MELEE | CollectorType::RANGED))
                stats[STATS_TYPE_ATTACK_POWER] += perSecond * multiplier * 14.0f;  // 14 AP = 1 DPS
            else if (type_ & CollectorType::SPELL_DMG)
                stats[STATS_TYPE_SPELL_POWER] += perSecond * multiplier * 0.5f;
            break;
        }
        case SPELL_AURA_PERIODIC_HEAL:
        {
            // Self-heals are not healing power for the bot's role.
            if (effectInfo.TargetA.GetTarget() == TARGET_UNIT_CASTER)
                break;

            float perSecond = effectInfo.Amplitude ? (val * 1000.0f / effectInfo.Amplitude) : val;
            stats[STATS_TYPE_HEAL_POWER] += perSecond * multiplier;
            break;
        }
        case SPELL_AURA_MOD_INCREASE_HEALTH:
            stats[STATS_TYPE_STAMINA] += val * multiplier / 15;
            break;
        case SPELL_AURA_SCHOOL_ABSORB:
        {
            int32 schoolType = effectInfo.MiscValue;
            if (schoolType & SPELL_SCHOOL_MASK_NORMAL)
                stats[STATS_TYPE_STAMINA] += val * multiplier / 15;
            break;
        }
        case SPELL_AURA_MOD_ATTACK_POWER:
            if (type_ & CollectorType::MELEE)
                stats[STATS_TYPE_ATTACK_POWER] += val * multiplier;
            break;
        case SPELL_AURA_MOD_RANGED_ATTACK_POWER:
            if (type_ & CollectorType::RANGED)
                stats[STATS_TYPE_ATTACK_POWER] += val * multiplier;
            break;
        case SPELL_AURA_MOD_SHIELD_BLOCKVALUE:
            stats[STATS_TYPE_BLOCK_VALUE] += val * multiplier;
            break;
        case SPELL_AURA_MOD_STAT:
        {
            int32 statType = effectInfo.MiscValue;
            switch (statType)
            {
                case STAT_STRENGTH:
                    stats[STATS_TYPE_STRENGTH] += val * multiplier;
                    break;
                case STAT_AGILITY:
                    stats[STATS_TYPE_AGILITY] += val * multiplier;
                    break;
                case STAT_STAMINA:
                    stats[STATS_TYPE_STAMINA] += val * multiplier;
                    break;
                case STAT_INTELLECT:
                    stats[STATS_TYPE_INTELLECT] += val * multiplier;
                    break;
                case STAT_SPIRIT:
                    stats[STATS_TYPE_SPIRIT] += val * multiplier;
                    break;
                case -1:  // Stat all
                    stats[STATS_TYPE_STRENGTH] += val * multiplier;
                    stats[STATS_TYPE_AGILITY] += val * multiplier;
                    stats[STATS_TYPE_STAMINA] += val * multiplier;
                    stats[STATS_TYPE_INTELLECT] += val * multiplier;
                    stats[STATS_TYPE_SPIRIT] += val * multiplier;
                    break;
                default:
                    break;
            }
            break;
        }
        case SPELL_AURA_MOD_RESISTANCE:
        {
            int32 statType = effectInfo.MiscValue;
            if (statType & SPELL_SCHOOL_MASK_NORMAL)  // physical
                stats[STATS_TYPE_ARMOR] += val * multiplier;
            // Threat and magic resistance are weighted for lasting effects, not for a burst on a cooldown
            if (permanent)
                CollectMagicResistance(statType, val * multiplier);
            break;
        }
        case SPELL_AURA_MOD_THREAT:
        {
            // Percent change of the threat caused; only all-school auras, which is every one on items and enchants
            if (permanent && (effectInfo.MiscValue & SPELL_SCHOOL_MASK_ALL) == SPELL_SCHOOL_MASK_ALL)
                stats[STATS_TYPE_THREAT_REDUCTION] -= val * multiplier;
            break;
        }
        case SPELL_AURA_MOD_RATING:
        {
            for (uint32 rating = CR_WEAPON_SKILL; rating < MAX_COMBAT_RATING; ++rating)
            {
                if (effectInfo.MiscValue & (1 << rating))
                {
                    switch (rating)
                    {
                        case CR_DEFENSE_SKILL:
                            stats[STATS_TYPE_DEFENSE] += val * multiplier;
                            break;
                        case CR_DODGE:
                            stats[STATS_TYPE_DODGE] += val * multiplier;
                            break;
                        case CR_PARRY:
                            stats[STATS_TYPE_PARRY] += val * multiplier;
                            break;
                        case CR_BLOCK:
                            stats[STATS_TYPE_BLOCK_RATING] += val * multiplier;
                            break;
                        case CR_HIT_MELEE:
                            if (type_ & CollectorType::MELEE)
                                stats[STATS_TYPE_HIT] += val * multiplier;
                            break;
                        case CR_HIT_RANGED:
                            if (type_ & CollectorType::RANGED)
                                stats[STATS_TYPE_HIT] += val * multiplier;
                            break;
                        case CR_HIT_SPELL:
                            if (type_ & CollectorType::SPELL)
                                stats[STATS_TYPE_HIT] += val * multiplier;
                            break;
                        case CR_CRIT_MELEE:
                            if (type_ & CollectorType::MELEE)
                                stats[STATS_TYPE_CRIT] += val * multiplier;
                            break;
                        case CR_CRIT_RANGED:
                            if (type_ & CollectorType::RANGED)
                                stats[STATS_TYPE_CRIT] += val * multiplier;
                            break;
                        case CR_CRIT_SPELL:
                            if (type_ & CollectorType::SPELL)
                                stats[STATS_TYPE_CRIT] += val * multiplier;
                            break;
                        case CR_HASTE_MELEE:
                            if (type_ & CollectorType::MELEE)
                                stats[STATS_TYPE_HASTE] += val * multiplier;
                            break;
                        case CR_HASTE_RANGED:
                            if (type_ & CollectorType::RANGED)
                                stats[STATS_TYPE_HASTE] += val * multiplier;
                            break;
                        case CR_HASTE_SPELL:
                            if (type_ & CollectorType::SPELL)
                                stats[STATS_TYPE_HASTE] += val * multiplier;
                            break;
                        case CR_EXPERTISE:
                            stats[STATS_TYPE_EXPERTISE] += val * multiplier;
                            break;
                        case CR_ARMOR_PENETRATION:
                            stats[STATS_TYPE_ARMOR_PENETRATION] += val * multiplier;
                            break;
                        default:
                            break;
                    }
                }
            }
            break;
        }
        case SPELL_AURA_MOD_POWER_REGEN:
        {
            int32 powerType = effectInfo.MiscValue;
            switch (powerType)
            {
                case POWER_MANA:
                    stats[STATS_TYPE_MANA_REGENERATION] += val * multiplier;
                    break;
                default:
                    break;
            }
            break;
        }
        case SPELL_AURA_MOD_INCREASE_HEALTH_2:
            // Same as SPELL_AURA_MOD_INCREASE_HEALTH: flat max health -> stamina (15 hp per stamina)
            stats[STATS_TYPE_STAMINA] += val * multiplier / 15;
            break;
        case SPELL_AURA_MOD_POWER_COST_SCHOOL:
            // The DBC value is negative. Only all-magic masks count; one school needs spec-aware weights.
            if ((effectInfo.MiscValue & SPELL_SCHOOL_MASK_MAGIC) != SPELL_SCHOOL_MASK_MAGIC)
                break;
            stats[STATS_TYPE_MANA_REGENERATION] += -val * multiplier;
            break;
        case SPELL_AURA_PROC_TRIGGER_SPELL:
        {
            // Scripted procs (e.g. Idol of Mutilation) can store non-damage data in the
            // base points; only value procs with an explicit trigger spell.
            if (effectInfo.TriggerSpell && canNextTrigger)
                CollectSpellStats(effectInfo.TriggerSpell, multiplier, triggerCooldown);
            break;
        }
        case SPELL_AURA_PERIODIC_TRIGGER_SPELL:
        {
            if (canNextTrigger)
                CollectSpellStats(effectInfo.TriggerSpell, multiplier, triggerCooldown);
            break;
        }
        case SPELL_AURA_ADD_TARGET_TRIGGER:
        {
            if (canNextTrigger)
                CollectSpellStats(effectInfo.TriggerSpell, multiplier, triggerCooldown);
            break;
        }
        case SPELL_AURA_MOD_CRIT_DAMAGE_BONUS:
        {
            if (type_ != CollectorType::SPELL_HEAL)
            {
                int32 statType = effectInfo.MiscValue;
                if (statType & SPELL_SCHOOL_MASK_NORMAL)  // physical
                    stats[STATS_TYPE_CRIT] += 30 * val * multiplier;
            }
            break;
        }
        default:
            break;
    }
}

float StatsCollector::AverageValue(SpellEffectInfo const& effectInfo, SpellInfo const* spellInfo)
{
    float basePoints = effectInfo.BasePoints;
    int32 randomPoints = effectInfo.DieSides;

    switch (randomPoints)
    {
        case 0:
            break;
        case 1:
            basePoints += 1;
            break;
        default:
            float randvalue = (1 + randomPoints) / 2.0f;
            basePoints += randvalue;
            break;
    }

    // Level-scaled effects (mirrors SpellEffectInfo::CalcValue in the core)
    if (spellInfo && lvl_ > 0 && effectInfo.RealPointsPerLevel != 0.0f)
    {
        int32 level = lvl_;
        if (spellInfo->MaxLevel > 0 && level > int32(spellInfo->MaxLevel))
            level = int32(spellInfo->MaxLevel);
        else if (level < int32(spellInfo->BaseLevel))
            level = int32(spellInfo->BaseLevel);
        level -= int32(std::max(spellInfo->BaseLevel, spellInfo->SpellLevel));
        basePoints += level * effectInfo.RealPointsPerLevel;
    }

    return basePoints;
}

bool StatsCollector::CheckSpellValidation(uint32 spellFamilyName, flag96 spelFalimyFlags, bool strict)
{
    if (PlayerbotAI::Class2SpellFamilyName(cls_) != spellFamilyName)
        return false;

    bool isHealingSpell = PlayerbotAI::IsHealingSpell(spellFamilyName, spelFalimyFlags);
    // strict to healer
    if (strict && (type_ & CollectorType::SPELL_HEAL))
    {
        return isHealingSpell;
    }

    if (!(type_ & CollectorType::SPELL_HEAL) && isHealingSpell)
        return false;

    // spells for caster/melee/tank are ambiguous
    if (cls_ == CLASS_DRUID && spellFamilyName == SPELLFAMILY_DRUID && (type_ & CollectorType::MELEE))
    {
        uint32 castingFlagsA = 0x4 | 0x2 | 0x1 | 0x200000;  // starfire | moonfire | wrath | insect swarm
        uint32 castingFlagsB = 0x0;
        uint32 castingFlagsC = 0x0;
        flag96 invalidFlags = {castingFlagsA, castingFlagsB, castingFlagsC};
        if (spelFalimyFlags & invalidFlags)
            return false;
    }

    if (cls_ == CLASS_PALADIN && spellFamilyName == SPELLFAMILY_PALADIN && (type_ & CollectorType::MELEE_TANK))
    {
        uint32 retributionFlagsA = 0x0;
        uint32 retributionFlagsB = 0x8000;  // crusader strike
        uint32 retributionFlagsC = 0x0;
        flag96 invalidFlags = {retributionFlagsA, retributionFlagsB, retributionFlagsC};
        if (spelFalimyFlags & invalidFlags)
            return false;
    }

    if (cls_ == CLASS_PALADIN && spellFamilyName == SPELLFAMILY_PALADIN && (type_ & CollectorType::MELEE_DMG))
    {
        uint32 retributionFlagsA = 0x0;
        uint32 retributionFlagsB = 0x100000 | 0x40;  // shield of righteouness | holy shield
        uint32 retributionFlagsC = 0x0;
        flag96 invalidFlags = {retributionFlagsA, retributionFlagsB, retributionFlagsC};
        if (spelFalimyFlags & invalidFlags)
            return false;
    }

    if (cls_ == CLASS_SHAMAN && spellFamilyName == SPELLFAMILY_SHAMAN && (type_ & CollectorType::SPELL_DMG))
    {
        uint32 meleeFlagsA = 0x0;
        uint32 meleeFlagsB = 0x1000010;  // stromstrike
        uint32 meleeFlagsC = 0x4;        // lava lash
        flag96 invalidFlags = {meleeFlagsA, meleeFlagsB, meleeFlagsC};
        if (spelFalimyFlags & invalidFlags)
            return false;
    }

    if (cls_ == CLASS_SHAMAN && spellFamilyName == SPELLFAMILY_SHAMAN && (type_ & CollectorType::MELEE_DMG))
    {
        uint32 casterFlagsA = 0x0;
        uint32 casterFlagsB = 0x1000;  // lava burst
        uint32 casterFlagsC = 0x0;
        flag96 invalidFlags = {casterFlagsA, casterFlagsB, casterFlagsC};
        if (spelFalimyFlags & invalidFlags)
            return false;
    }

    return true;
}
