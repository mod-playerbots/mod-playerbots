/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakHealing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <string>
#include <tuple>
#include <vector>

#include "AnubarakCommon.h"
#include "AnubarakHands.h"
#include "AnubarakPhases.h"
#include "AnubarakSideTanks.h"
#include "AnubarakSpheres.h"
#include "AnubarakThreat.h"
#include "BossAuraTriggers.h"
#include "Creature.h"
#include "Group.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "ToCData.h"
#include "ToCSharedHelpers.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr float ANUBARAK_SWARM_TANK_URGENT_PCT = 50.0f;
constexpr float ANUBARAK_SWARM_TANK_TOPOFF_PCT = 90.0f;
constexpr float ANUBARAK_SWARM_COLD_TOPOFF_PCT = 50.0f;
constexpr float ANUBARAK_SWARM_COLD_HEALER_TANK_PCT = 35.0f;
constexpr int32 ANUBARAK_SWARM_MIN_DRAIN = 250;
constexpr uint32 ANUBARAK_SWARM_HOT_HP = 1200;
constexpr uint32 ANUBARAK_SWARM_FLOOR_HP = 750;
constexpr int32 ANUBARAK_COLD_RESCUE_MARGIN_MS = 300;
constexpr int32 ANUBARAK_MASTERY_ROUND_MS = 1500;
constexpr uint32 ANUBARAK_MASTERY_MIN_CARRIERS = 2;
constexpr uint32 SPELL_WEAKENED_SOUL = 6788;

constexpr uint32 REBIRTH_RANKS[] = {48477, 26994, 20748, 20747, 20742, 20739, 20484};

bool RebirthReady(Player* player)
{
    if (player->getClass() != CLASS_DRUID)
        return false;

    for (uint32 rank : REBIRTH_RANKS)
        if (player->HasSpell(rank))
            return !player->GetSpellHistory()->HasCooldown(rank);

    return false;
}

static bool HealCovered(Unit* member)
{
    return !member->GetAuraEffectsByType(SPELL_AURA_PERIODIC_HEAL).empty() ||
           !member->GetAuraEffectsByType(SPELL_AURA_SCHOOL_ABSORB).empty();
}

static char const* const COLD_CARRIER_COVERS[] = {"power word: shield", "renew", "rejuvenation", "lifebloom",
                                                  "riptide"};

static char const* ColdCarrierCover(PlayerbotAI* botAI, Player* member)
{
    Player* bot = botAI->GetBot();
    if (bot->getClass() == CLASS_PALADIN || HealCovered(member) ||
        !member->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, member)))
        return nullptr;

    for (char const* cover : COLD_CARRIER_COVERS)
    {
        if (std::strcmp(cover, "power word: shield") == 0 && member->HasAura(SPELL_WEAKENED_SOUL))
            continue;

        if (botAI->CanCastSpell(cover, member))
            return cover;
    }

    return nullptr;
}

static char const* const SWARM_HOTS[] = {"riptide", "renew", "rejuvenation"};

static char const* SwarmHot(PlayerbotAI* botAI, Player* member)
{
    Player* bot = botAI->GetBot();
    if (member == bot || bot->getClass() == CLASS_PALADIN || IsAnubarakTankPlayer(member) ||
        member->GetHealth() >= ANUBARAK_SWARM_HOT_HP ||
        member->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, member)) ||
        !member->GetAuraEffectsByType(SPELL_AURA_PERIODIC_HEAL).empty())
        return nullptr;

    for (char const* hot : SWARM_HOTS)
        if (botAI->CanCastSpell(hot, member))
            return hot;

    return nullptr;
}

static int64 SwarmHealthLeft(Player* member)
{
    int64 left = member->GetHealth();
    for (AuraEffect const* shield : member->GetAuraEffectsByType(SPELL_AURA_SCHOOL_ABSORB))
        if (shield->GetMiscValue() & SPELL_SCHOOL_MASK_NATURE)
            left += std::max(0, shield->GetAmount());

    return left;
}

static bool SwarmFloor(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot->IsAlive() || !PlayerbotAI::IsHeal(bot) || !AnubarakSwarmHealing(botAI))
        return false;

    int64 const left = SwarmHealthLeft(bot);
    return left < ANUBARAK_SWARM_HOT_HP &&
           (left < ANUBARAK_SWARM_FLOOR_HP || bot->GetAuraEffectsByType(SPELL_AURA_PERIODIC_HEAL).empty());
}

static std::vector<ObjectGuid> const& ColdCarriers(Player* bot)
{
    thread_local ToCGroupMemo<std::vector<ObjectGuid>> memo;
    return memo.Get(bot, [bot](std::vector<ObjectGuid>& carriers)
    {
        uint32 const cold = sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, bot);
        ForEachGroupMember(bot, [&](Player* member)
        {
            if (member->IsAlive() && member->HasAura(cold))
                carriers.push_back(member->GetGUID());

            return false;
        });
    });
}

static std::vector<ObjectGuid> const& TankPlayers(Player* bot)
{
    thread_local ToCGroupMemo<std::vector<ObjectGuid>> memo;
    return memo.Get(bot, [bot](std::vector<ObjectGuid>& tanks)
    {
        ForEachGroupMember(bot, [&](Player* member)
        {
            if (IsAnubarakTankPlayer(member))
                tanks.push_back(member->GetGUID());

            return false;
        });
    });
}

constexpr uint32 SPELL_ANTI_MAGIC_SHELL = 48707;

struct ColdTick
{
    bool due = false;
    int32 inMs = 0;
    int32 damage = 0;
    int64 left = 0;
};

static ColdTick NextColdTick(Player* member)
{
    ColdTick tick;
    Aura* cold = member->GetAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, member));
    AuraEffect* effect = cold ? cold->GetEffect(EFFECT_0) : nullptr;
    if (!effect || effect->GetAuraType() != SPELL_AURA_PERIODIC_DAMAGE ||
        (cold->GetDuration() >= 0 && cold->GetDuration() < effect->GetPeriodicTimer()))
        return tick;

    tick.due = true;
    tick.inMs = std::max(0, effect->GetPeriodicTimer());
    float const taken =
        member->GetTotalAuraMultiplierByMiscMask(SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN, SPELL_SCHOOL_MASK_FROST);
    tick.damage = member->IsImmunedToDamage(SPELL_SCHOOL_MASK_FROST)
                      ? 0
                      : static_cast<int32>(static_cast<float>(effect->GetAmount()) * taken);

    int64 health = member->GetHealth();
    int64 absorb = 0;
    int64 shell = 0;
    int64 shellPct = 0;
    for (AuraEffect const* shield : member->GetAuraEffectsByType(SPELL_AURA_SCHOOL_ABSORB))
    {
        if (!(shield->GetMiscValue() & SPELL_SCHOOL_MASK_FROST))
            continue;

        if (shield->GetId() != SPELL_ANTI_MAGIC_SHELL)
        {
            absorb += std::max(0, shield->GetAmount());
            continue;
        }

        int32 const shellLeftMs = shield->GetBase()->GetDuration();
        if (shellLeftMs >= 0 && shellLeftMs < tick.inMs)
            continue;

        shell += std::max(0, shield->GetAmount());
        shellPct = shield->GetSpellInfo()->Effects[EFFECT_0].CalcValue();
    }

    auto const soak = [&absorb, &shell, shellPct](int64 hit)
    {
        int64 const plain = std::min(absorb, hit);
        absorb -= plain;
        int64 const shelled = std::min(shell, (hit - plain) * shellPct / 100);
        shell -= shelled;
        return hit - plain - shelled;
    };

    AuraEffect const* swarm =
        member->GetAuraEffect(sSpellMgr->GetSpellIdForDifficulty(SPELL_LEECHING_SWARM, member), EFFECT_0);
    if (swarm && swarm->GetAmplitude() > 0)
    {
        for (int32 at = swarm->GetPeriodicTimer(); at < tick.inMs && health > 0; at += swarm->GetAmplitude())
        {
            int64 const drain = std::max<int64>(ANUBARAK_SWARM_MIN_DRAIN, health * swarm->GetAmount() / 100);
            health = std::max<int64>(0, health - soak(drain));
        }
    }

    tick.left = health + absorb + std::min(shell, std::max<int64>(0, tick.damage - absorb) * shellPct / 100);
    return tick;
}

constexpr uint32 SPELL_CLOAK_OF_SHADOWS = 31224;
constexpr uint32 SPELL_DISPERSION = 47585;
constexpr uint32 SPELL_DIVINE_PROTECTION = 498;
constexpr uint32 SPELL_SHAMANISTIC_RAGE = 30823;
constexpr uint32 SPELL_BARKSKIN = 22812;

constexpr std::array<uint32, 8> COLD_SELF_SAVES = {
    SPELL_CLOAK_OF_SHADOWS, SPELL_ICE_BLOCK,         SPELL_DIVINE_SHIELD,    SPELL_ANTI_MAGIC_SHELL,
    SPELL_DISPERSION,       SPELL_DIVINE_PROTECTION, SPELL_SHAMANISTIC_RAGE, SPELL_BARKSKIN};

static bool ColdTickDeadly(ColdTick const& tick)
{
    return tick.due && tick.left - tick.damage <= ANUBARAK_SWARM_MIN_DRAIN;
}

static AnubarakHealDuty ClassHealDuty(Player* healer)
{
    switch (healer->getClass())
    {
        case CLASS_PRIEST:
        case CLASS_DRUID:
            return AnubarakHealDuty::Cold;
        default:
            return AnubarakHealDuty::Tank;
    }
}

static AnubarakHealDuty DutyOf(AnubarakState const& state, ObjectGuid const& healer)
{
    auto const duty = state.healDuty.find(healer);
    return duty != state.healDuty.end() ? duty->second : AnubarakHealDuty::None;
}

static void SetHealDuties(AnubarakState& state, std::vector<Player*> healers)
{
    std::sort(healers.begin(), healers.end(),
              [](Player* lhs, Player* rhs) { return lhs->GetGUID() < rhs->GetGUID(); });
    size_t const cold = static_cast<size_t>(std::count_if(
        healers.begin(), healers.end(),
        [](Player* healer) { return ClassHealDuty(healer) == AnubarakHealDuty::Cold; }));

    bool const oneSided = healers.size() >= 2 && (cold == 0 || cold == healers.size());
    for (Player* healer : healers)
    {
        AnubarakHealDuty duty = ClassHealDuty(healer);
        if (oneSided && healer == healers.front())
            duty = duty == AnubarakHealDuty::Cold ? AnubarakHealDuty::Tank : AnubarakHealDuty::Cold;

        state.healDuty[healer->GetGUID()] = duty;
    }

    state.healDutySet = true;
}

static bool HealerReaches(Player* healer, Player* member)
{
    if (healer == member)
        return true;

    PlayerbotAI* healerAI = GET_PLAYERBOT_AI(healer);
    return healerAI && healer->IsWithinDistInMap(member, healerAI->GetRange("heal")) &&
           healer->IsWithinLOSInMap(member);
}

struct ColdCarrierAtRisk
{
    Player* member;
    ColdTick tick;
    bool coming;
};

static std::vector<ObjectGuid> HealsOnTheWay(Player* healer, bool own = false)
{
    thread_local ToCGroupMemo<std::vector<HealOnTheWay>> memo;
    std::vector<HealOnTheWay> const& heals =
        memo.Get(healer, [healer](std::vector<HealOnTheWay>& casts)
        {
            ForEachGroupMember(healer, [&](Player* member)
            {
                if (!member->IsAlive())
                    return false;

                for (CurrentSpellTypes const type : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
                {
                    Spell const* spell = member->GetCurrentSpell(type);
                    if (spell && spell->GetSpellInfo()->IsPositive() && !spell->m_targets.GetUnitTargetGUID().IsEmpty())
                        casts.push_back({member->GetGUID(), spell->m_targets.GetUnitTargetGUID()});
                }

                return false;
            });
        });

    std::vector<ObjectGuid> targets;
    for (HealOnTheWay const& heal : heals)
        if (own || heal.caster != healer->GetGUID())
            targets.push_back(heal.target);

    return targets;
}

static AnubarakState* RefreshColdHeals(PlayerbotAI* botAI, AnubarakState* state)
{
    if (!AnubarakSwarmHealing(botAI))
        return nullptr;

    if (!state)
        return nullptr;

    uint32 const now = getMSTime();
    if (state->coldMemoValid && state->coldMemoMs == now)
        return state;

    state->coldMemoValid = true;
    state->coldMemoMs = now;

    Player* bot = botAI->GetBot();
    std::vector<Player*> healers;
    std::vector<ColdCarrierAtRisk> atRisk;
    std::vector<ObjectGuid> const onTheWay = HealsOnTheWay(bot, true);
    ForEachGroupMember(bot, [&](Player* member)
    {
        if (!member->IsAlive())
            return false;

        if (PlayerbotAI::IsHeal(member) && GET_PLAYERBOT_AI(member))
            healers.push_back(member);

        ColdTick const tick = NextColdTick(member);
        if (ColdTickDeadly(tick))
            atRisk.push_back({member, tick,
                              std::find(onTheWay.begin(), onTheWay.end(), member->GetGUID()) != onTheWay.end()});

        return false;
    });

    if (!state->healDutySet)
        SetHealDuties(*state, healers);

    state->coldHealersAlive = 0;
    state->tankHealersAlive = 0;
    for (Player* healer : healers)
    {
        state->healDuty.try_emplace(healer->GetGUID(), ClassHealDuty(healer));
        ++(DutyOf(*state, healer->GetGUID()) == AnubarakHealDuty::Cold ? state->coldHealersAlive
                                                                        : state->tankHealersAlive);
    }

    auto const living = [&healers](ObjectGuid const& guid)
    {
        return std::any_of(healers.begin(), healers.end(),
                           [&guid](Player* healer) { return healer->GetGUID() == guid; });
    };
    auto const risky = [&atRisk](ObjectGuid const& guid)
    {
        return std::any_of(atRisk.begin(), atRisk.end(),
                           [&guid](ColdCarrierAtRisk const& carrier) { return carrier.member->GetGUID() == guid; });
    };

    std::vector<ObjectGuid> ended;
    for (auto const& [healer, carrier] : state->coldOf)
        if (!living(healer) || !risky(carrier))
            ended.push_back(healer);

    for (ObjectGuid const& healer : ended)
        state->coldOf.erase(healer);

    for (ColdCarrierAtRisk const& carrier : atRisk)
        if (living(carrier.member->GetGUID()))
            state->coldOf[carrier.member->GetGUID()] = carrier.member->GetGUID();

    std::sort(atRisk.begin(), atRisk.end(), [](ColdCarrierAtRisk const& lhs, ColdCarrierAtRisk const& rhs)
    {
        return std::make_tuple(lhs.tick.inMs, lhs.coming, lhs.tick.left, lhs.member->GetGUID()) <
               std::make_tuple(rhs.tick.inMs, rhs.coming, rhs.tick.left, rhs.member->GetGUID());
    });

    state->coldAtRisk.clear();
    for (ColdCarrierAtRisk const& carrier : atRisk)
    {
        ObjectGuid const guid = carrier.member->GetGUID();
        state->coldAtRisk.push_back(guid);
        if (std::any_of(state->coldOf.begin(), state->coldOf.end(),
                        [&guid](auto const& duty) { return duty.second == guid; }))
            continue;

        Player* nearest = nullptr;
        float nearestDist = 0.0f;
        for (Player* healer : healers)
        {
            if (DutyOf(*state, healer->GetGUID()) != AnubarakHealDuty::Cold || state->coldOf.count(healer->GetGUID()) ||
                !HealerReaches(healer, carrier.member))
                continue;

            float const dist = healer->GetExactDist(carrier.member);
            if (!nearest || dist < nearestDist || (!(nearestDist < dist) && healer->GetGUID() < nearest->GetGUID()))
            {
                nearest = healer;
                nearestDist = dist;
            }
        }

        if (nearest)
            state->coldOf[nearest->GetGUID()] = guid;
    }

    return state;
}

static constexpr uint8 SWARM_HEAL_TIERS = 4;
static constexpr uint8 SWARM_HEAL_HOT = 1;
static constexpr uint8 SWARM_HEAL_TANK_TOPOFF = 2;
static constexpr uint8 SWARM_HEAL_COLD_TOPOFF = 3;

static uint8 SwarmHealTier(PlayerbotAI* botAI, Player* member, uint32 cold)
{
    float const pct = member->GetHealthPct();
    bool const tank = IsAnubarakTankPlayer(member);
    bool const carrier = member->HasAura(cold);
    if (carrier && ColdCarrierCover(botAI, member))
        return 0;
    if (SwarmHot(botAI, member))
        return SWARM_HEAL_HOT;
    if (tank && pct < ANUBARAK_SWARM_TANK_TOPOFF_PCT)
        return SWARM_HEAL_TANK_TOPOFF;
    if (carrier && pct < ANUBARAK_SWARM_COLD_TOPOFF_PCT)
        return SWARM_HEAL_COLD_TOPOFF;

    return SWARM_HEAL_TIERS;
}

// has to list everyone SwarmHealTier ranks under SWARM_HEAL_TIERS, so change both together
static std::vector<ObjectGuid> const& SwarmHealable(Player* bot)
{
    thread_local ToCGroupMemo<std::vector<ObjectGuid>> memo;
    return memo.Get(bot, [bot](std::vector<ObjectGuid>& healable)
    {
        uint32 const cold = sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, bot);
        ForEachGroupMember(bot, [&](Player* member)
        {
            bool listed = member->HasAura(cold);
            if (!listed && IsAnubarakTankPlayer(member))
                listed = member->GetHealthPct() < ANUBARAK_SWARM_TANK_TOPOFF_PCT;
            else if (!listed)
                listed = member->GetHealth() < ANUBARAK_SWARM_HOT_HP &&
                         member->GetAuraEffectsByType(SPELL_AURA_PERIODIC_HEAL).empty();

            if (listed)
                healable.push_back(member->GetGUID());

            return false;
        });
    });
}

static bool TryCast(PlayerbotAI* botAI, char const* spell, Unit* target)
{
    return botAI->CanCastSpell(spell, target) && botAI->CastSpell(spell, target);
}

static char const* const COLD_RESCUE_DEFENSIVES[] = {"divine shield", "divine protection", "barkskin"};
static char const* const COLD_RESCUE_INSTANTS[] = {"holy shock", "riptide"};
static char const* const COLD_RESCUE_HEALS[] = {"flash of light", "flash heal",   "lesser healing wave",
                                                "nourish",        "regrowth",     "holy light",
                                                "greater heal",   "healing wave"};

constexpr float ANUBARAK_COLD_HEAL_PCT = 90.0f;
constexpr float ANUBARAK_COLD_HEAL_HELD_PCT = 70.0f;
constexpr float ANUBARAK_HELD_TANK_PCT = 90.0f;
constexpr float ANUBARAK_HELD_RAID_PCT = 85.0f;
constexpr uint32 SPELL_PRAYER_OF_MENDING = 33076;

bool LastingHeal(uint32 spellId)
{
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && !info->IsAffectingArea() &&
           (info->HasAura(SPELL_AURA_PERIODIC_HEAL) || info->HasAura(SPELL_AURA_SCHOOL_ABSORB) ||
            info->GetFirstRankSpell()->Id == SPELL_PRAYER_OF_MENDING);
}

constexpr float ANUBARAK_PLEA_MANA_PCT = 80.0f;
constexpr float ANUBARAK_PLEA_SAFE_PCT = 50.0f;
constexpr float ANUBARAK_INNERVATE_MANA_PCT = 70.0f;
constexpr float ANUBARAK_MANA_RETURN_PCT = 70.0f;

static bool AnubarakManaWindow(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return bot && AnubarakHeroic(bot) && AnubarakEngaged(botAI) && !bot->HasAura(SPELL_MARK);
}

constexpr uint32 SPELL_SHADOWFIEND = 34433;
constexpr uint32 SPELL_PAIN_SUPPRESSION = 33206;
constexpr uint32 SPELL_GUARDIAN_SPIRIT = 47788;
constexpr char const* TANK_RESCUES[] = {"lay on hands", "pain suppression", "guardian spirit"};

constexpr uint32 SPELL_LUST_EXHAUSTION = 57723;
constexpr uint32 SPELL_LUST_SATED = 57724;

constexpr float ANUBARAK_TOPUP_PCT = 40.0f;
constexpr float ANUBARAK_TOPUP_TAP_MANA_PCT = 95.0f;
constexpr float ANUBARAK_TOPUP_TAP_HEALTH_PCT = 50.0f;
constexpr float ANUBARAK_TOPUP_EVOCATION_MANA_PCT = 60.0f;
constexpr float ANUBARAK_SWARM_TAP_MANA_PCT = 60.0f;
constexpr float ANUBARAK_SWARM_WATER_SHIELD_MANA_PCT = 30.0f;

static bool SwarmTapDue(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetPowerPct(POWER_MANA) >= ANUBARAK_SWARM_TAP_MANA_PCT ||
        bot->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, bot)))
        return false;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "life tap")->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    return info && static_cast<int64>(bot->GetHealth()) >=
                       static_cast<int64>(info->Effects[EFFECT_0].CalcValue(bot)) + ANUBARAK_SWARM_HOT_HP;
}

static bool BurrowerOnBot(Player* bot)
{
    std::vector<Creature*> const burrowers = GetAnubarakBurrowers(bot);
    return std::any_of(burrowers.begin(), burrowers.end(),
                       [bot](Creature* burrower) { return burrower->GetVictim() == bot; });
}

constexpr uint32 SPELL_JUDGEMENT_OF_LIGHT_CAST = 20271;
constexpr uint32 SPELL_JUDGEMENT_OF_LIGHT = 20185;
constexpr int32 ANUBARAK_LIGHT_REFRESH_MS = 3000;
constexpr float ANUBARAK_LIGHT_HEALER_MANA_HANDICAP = 20.0f;

static bool CanJudgeLight(Player* paladin, Creature* boss)
{
    if (paladin->getClass() != CLASS_PALADIN || !paladin->IsAlive() || !GET_PLAYERBOT_AI(paladin) ||
        paladin->HasAura(SPELL_MARK) || !ReadyInstant(paladin, SPELL_JUDGEMENT_OF_LIGHT_CAST) ||
        AnubarakThreatCapped(paladin))
        return false;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(SPELL_JUDGEMENT_OF_LIGHT_CAST);
    return info && paladin->IsWithinCombatRange(boss, info->GetMaxRange(false, paladin)) &&
           paladin->IsWithinLOSInMap(boss);
}

constexpr uint32 SPELL_HEALING_STREAM_FIRST_RANK = 5394;
constexpr uint32 SPELL_MANA_TIDE_FIRST_RANK = 16190;
}

Player* GetAnubarakBattleResTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AnubarakState const* state = bot ? StateOf(botAI) : nullptr;
    if (!state || !RebirthReady(bot) || bot->HasAura(SPELL_MARK))
        return nullptr;

    bool const surfaced = state->phaseValue == AnubarakPhase::Surface || state->phaseValue == AnubarakPhase::Swarm;
    ObjectGuid const pickup =
        surfaced || BurrowerOn(bot, *state, state->mainTank) ? PickupGuid(bot, *state) : ObjectGuid::Empty;
    thread_local ToCGroupMemo<ObjectGuid> druidMemo;
    ObjectGuid const druid = druidMemo.Get(
        bot,
        [bot, &pickup](ObjectGuid& first)
        {
            bool firstTank = false;
            ForEachGroupMember(bot, [&](Player* member)
            {
                if (!member->IsAlive() || !GET_PLAYERBOT_AI(member) || member->HasAura(SPELL_MARK) ||
                    !RebirthReady(member) || member->GetGUID() == pickup)
                    return false;

                bool const tank = IsAnubarakTankPlayer(member);
                if (first.IsEmpty() || (firstTank && !tank) || (firstTank == tank && member->GetGUID() < first))
                {
                    first = member->GetGUID();
                    firstTank = tank;
                }

                return false;
            });
        },
        pickup);

    if (druid != bot->GetGUID())
        return nullptr;

    auto const resable = [](Player* dead)
    {
        return dead && !dead->IsAlive() && dead->getDeathState() == DeathState::Corpse &&
               !dead->isResurrectRequested() &&
               (dead->HasPlayerFlag(PLAYER_FLAGS_GHOST) || !dead->GetUInt32Value(PLAYER_SELF_RES_SPELL));
    };

    for (ObjectGuid const& guid : state->deadSideTanks)
    {
        Player* tank = ObjectAccessor::GetPlayer(*bot, guid);
        if (resable(tank))
            return tank;
    }

    thread_local ToCGroupMemo<ObjectGuid> healerMemo;
    ObjectGuid const healer = healerMemo.Get(bot, [bot, &resable](ObjectGuid& lowest)
    {
        ForEachGroupMember(bot, [&](Player* member)
        {
            if (GET_PLAYERBOT_AI(member) && PlayerbotAI::IsHeal(member) && resable(member) &&
                (lowest.IsEmpty() || member->GetGUID() < lowest))
                lowest = member->GetGUID();

            return false;
        });
    });

    return healer.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, healer);
}

bool AnubarakSwarmSavesHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return bot && bot->IsAlive() && !IsAnubarakTankPlayer(bot) && AnubarakLeechingSwarmActive(botAI) &&
           !bot->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, bot)) && !BurrowerOnBot(bot);
}

bool AnubarakSwarmDeterrenceHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return bot && bot->IsAlive() && bot->getClass() == CLASS_HUNTER && AnubarakLeechingSwarmActive(botAI) &&
           !BurrowerOnBot(bot);
}

bool AnubarakSwarmWaterShieldHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return bot && bot->getClass() == CLASS_SHAMAN && IsToCDpsBot(bot) && AnubarakLeechingSwarmActive(botAI) &&
           bot->GetPowerPct(POWER_MANA) >= ANUBARAK_SWARM_WATER_SHIELD_MANA_PCT;
}

bool CastAnubarakColdCarrierCover(PlayerbotAI* botAI, Player* member)
{
    char const* cover = botAI && member ? ColdCarrierCover(botAI, member) : nullptr;
    return cover && botAI->CastSpell(cover, member);
}

bool CastAnubarakSwarmHot(PlayerbotAI* botAI, Player* member)
{
    char const* hot = botAI && member ? SwarmHot(botAI, member) : nullptr;
    return hot && botAI->CastSpell(hot, member);
}

float AnubarakColdHealPct(Player* member)
{
    return AnubarakHeroic(member) && !member->HasAura(SPELL_MARK) ? ANUBARAK_COLD_HEAL_HELD_PCT
                                                                 : ANUBARAK_COLD_HEAL_PCT;
}

bool AnubarakManaHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !PlayerbotAI::IsHeal(bot) || !AnubarakHeroic(bot) || !AnubarakEngaged(botAI))
        return false;

    AnubarakPhase const phase = GetAnubarakPhase(botAI);
    return phase == AnubarakPhase::Surface || phase == AnubarakPhase::Submerged;
}

bool AnubarakHealWaits(Player* target, uint32 spellId)
{
    if (!target || !target->IsAlive() || target->HasAura(SPELL_MARK))
        return false;

    float const pct = target->GetHealthPct();
    if (IsAnubarakTankPlayer(target))
        return pct >= ANUBARAK_HELD_TANK_PCT && !LastingHeal(spellId);

    if (target->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, target)))
        return pct >= ANUBARAK_COLD_HEAL_HELD_PCT && !LastingHeal(spellId);

    return pct >= ANUBARAK_HELD_RAID_PCT;
}

Player* GetAnubarakPenetratingColdHealTarget(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group || AnubarakSwarmHealing(botAI))
        return nullptr;

    if (!InToCInstance(bot))
        return nullptr;

    std::vector<ObjectGuid> const& carriers = ColdCarriers(bot);
    if (carriers.empty())
        return nullptr;

    uint32 const cold = sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, bot);
    float const range = botAI->GetRange("heal");
    std::vector<ObjectGuid> const onTheWay =
        AnubarakHeroic(bot) ? HealsOnTheWay(bot) : std::vector<ObjectGuid>();

    Player* lowest = nullptr;
    for (ObjectGuid const& guid : carriers)
    {
        Player* member = ObjectAccessor::GetPlayer(*bot, guid);
        if (!member || !member->IsInWorld() || !member->IsAlive() || member->GetMapId() != bot->GetMapId())
            continue;

        bool const hurt = member->GetHealthPct() < AnubarakColdHealPct(member) &&
                          std::find(onTheWay.begin(), onTheWay.end(), guid) == onTheWay.end();
        if (!member->HasAura(cold) || (!hurt && !ColdCarrierCover(botAI, member)))
            continue;

        if (!bot->IsWithinDistInMap(member, range) || !bot->IsWithinLOSInMap(member))
            continue;

        if (!lowest || member->GetHealthPct() < lowest->GetHealthPct())
            lowest = member;
    }

    return lowest;
}

bool IsAnubarakColdBubble(uint32 spellId) { return spellId == SPELL_ICE_BLOCK || spellId == SPELL_DIVINE_SHIELD; }

bool AnubarakColdBubbleUp(Player* bot)
{
    return bot && (bot->HasAura(SPELL_ICE_BLOCK) || bot->HasAura(SPELL_DIVINE_SHIELD));
}

uint32 GetAnubarakColdSelfSave(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || PlayerbotAI::IsHeal(bot) || !AnubarakEngaged(botAI) ||
        GetAnubarakPhase(botAI) != AnubarakPhase::Swarm || !NextColdTick(bot).due)
        return 0;

    for (uint32 const save : COLD_SELF_SAVES)
        if (bot->HasAura(save))
            return 0;

    bool const tank = PlayerbotAI::IsTank(bot);
    for (uint32 const save : COLD_SELF_SAVES)
    {
        if ((tank && save != SPELL_ANTI_MAGIC_SHELL && save != SPELL_DIVINE_PROTECTION) ||
            AnubarakSideTankKeepsDefensive(botAI, save))
            continue;

        if ((save == SPELL_DIVINE_SHIELD || save == SPELL_DIVINE_PROTECTION) && bot->HasAura(SPELL_FORBEARANCE))
            continue;
        if (save == SPELL_ICE_BLOCK && bot->HasAura(SPELL_HYPOTHERMIA))
            continue;

        if (botAI->CanCastSpell(save, bot))
            return save;
    }

    return 0;
}

AnubarakSwarmHealPick GetAnubarakSwarmHealPick(PlayerbotAI* botAI)
{
    AnubarakSwarmHealPick pick;
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AnubarakState const* state =
        bot && PlayerbotAI::IsHeal(bot) && AnubarakSwarmHealing(botAI) ? StateOf(botAI) : nullptr;
    if (!state)
        return pick;

    float const range = botAI->GetRange("heal");
    auto const reaches = [&](Player* member)
    {
        return member && member->IsAlive() && member->IsInMap(bot) && bot->IsWithinDistInMap(member, range) &&
               bot->IsWithinLOSInMap(member);
    };
    std::vector<ObjectGuid> const onTheWay = HealsOnTheWay(bot);
    auto const incoming = [&onTheWay](Player* member)
    { return std::find(onTheWay.begin(), onTheWay.end(), member->GetGUID()) != onTheWay.end(); };
    auto const lowestTank = [&](float below)
    {
        Player* lowest = nullptr;
        Player* open = nullptr;
        ForEachListed(bot, TankPlayers(bot), [&](Player* member)
        {
            if (!IsAnubarakTankPlayer(member) || member->GetHealthPct() >= below || !reaches(member))
                return false;

            if (!lowest || member->GetHealthPct() < lowest->GetHealthPct())
                lowest = member;
            if ((!open || member->GetHealthPct() < open->GetHealthPct()) && !incoming(member))
                open = member;

            return false;
        });

        return open ? open : lowest;
    };

    auto const take = [&](Player* target, bool rescue)
    {
        pick.target = target;
        pick.urgent = true;
        pick.rescue = rescue;
    };

    uint32 const cold = sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, bot);
    auto const tierPick = [&](uint8& bestTier)
    {
        Player* best = nullptr;
        bool bestIncoming = false;
        bestTier = SWARM_HEAL_TIERS;
        ForEachListed(bot, SwarmHealable(bot), [&](Player* member)
        {
            if (!member->IsAlive() || !bot->IsWithinDistInMap(member, range))
                return false;

            uint8 const tier = SwarmHealTier(botAI, member, cold);
            if (tier == SWARM_HEAL_TIERS || tier > bestTier)
                return false;

            bool const heading = tier == SWARM_HEAL_TANK_TOPOFF && incoming(member);
            bool const lower = !best || member->GetHealthPct() < best->GetHealthPct();
            bool const wins = tier < bestTier || (heading != bestIncoming ? !heading : lower);
            if (!wins || !bot->IsWithinLOSInMap(member))
                return false;

            bestTier = tier;
            best = member;
            bestIncoming = heading;
            return false;
        });

        return best;
    };

    if (ColdTickDeadly(NextColdTick(bot)))
        take(bot, true);
    else if (SwarmFloorHeal(botAI))
    {
        take(bot, false);
        pick.floor = true;
    }
    else if (DutyOf(*state, bot->GetGUID()) == AnubarakHealDuty::Cold)
    {
        auto const assigned = state->coldOf.find(bot->GetGUID());
        Player* carrier = assigned != state->coldOf.end() ? ObjectAccessor::GetPlayer(*bot, assigned->second) : nullptr;
        float const tankLine =
            state->tankHealersAlive ? ANUBARAK_SWARM_COLD_HEALER_TANK_PCT : ANUBARAK_SWARM_TANK_URGENT_PCT;
        if (reaches(carrier))
            take(carrier, true);
        else if (Player* tank = lowestTank(tankLine))
            take(tank, false);
        else if (!carrier)
        {
            uint8 tier = SWARM_HEAL_TIERS;
            Player* low = tierPick(tier);
            if (low && tier == SWARM_HEAL_TANK_TOPOFF)
                take(low, false);
        }
    }
    else if (Player* tank = lowestTank(ANUBARAK_SWARM_TANK_URGENT_PCT))
        take(tank, false);
    else
    {
        Player* first = nullptr;
        Player* open = nullptr;
        for (ObjectGuid const& guid : state->coldAtRisk)
        {
            Player* carrier = ObjectAccessor::GetPlayer(*bot, guid);
            if (!reaches(carrier))
                continue;

            bool covered = false;
            for (auto const& [healerGuid, carrierGuid] : state->coldOf)
            {
                Player* healer = carrierGuid == guid ? ObjectAccessor::GetPlayer(*bot, healerGuid) : nullptr;
                covered = covered || (healer && healer->IsAlive() && HealerReaches(healer, carrier));
            }

            if (covered)
                continue;

            if (!first)
                first = carrier;
            if (!incoming(carrier))
            {
                open = carrier;
                break;
            }
        }

        if (Player* carrier = open ? open : first)
            take(carrier, true);
    }

    if (!pick.target)
    {
        uint8 bestTier = SWARM_HEAL_TIERS;
        pick.target = tierPick(bestTier);
        if (pick.target)
            pick.hot = bestTier == SWARM_HEAL_HOT;
    }

    return pick;
}

bool CastAnubarakColdRescue(PlayerbotAI* botAI, Player* member)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !member)
        return false;

    ColdTick const tick = NextColdTick(member);
    if (!ColdTickDeadly(tick))
        return false;

    bool const shieldable = !member->HasAura(SPELL_WEAKENED_SOUL);
    if (member == bot)
    {
        for (char const* defensive : COLD_RESCUE_DEFENSIVES)
            if (TryCast(botAI, defensive, bot))
                return true;

        if (!shieldable && TryCast(botAI, "pain suppression", bot))
            return true;
    }

    if (shieldable && TryCast(botAI, "power word: shield", member))
        return true;

    for (char const* instant : COLD_RESCUE_INSTANTS)
        if (TryCast(botAI, instant, member))
            return true;

    if (member->HasAuraState(AURA_STATE_SWIFTMEND) && TryCast(botAI, "swiftmend", member))
        return true;

    for (char const* heal : COLD_RESCUE_HEALS)
    {
        uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", heal)->Get();
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (info && static_cast<int32>(info->CalcCastTime(bot)) + ANUBARAK_COLD_RESCUE_MARGIN_MS < tick.inMs &&
            TryCast(botAI, heal, member))
            return true;
    }

    return CastAnubarakColdCarrierCover(botAI, member);
}

char const* SwarmFloorHeal(PlayerbotAI* botAI)
{
    if (!botAI || !SwarmFloor(botAI))
        return nullptr;

    Player* bot = botAI->GetBot();
    int64 const left = SwarmHealthLeft(bot);
    if (!bot->HasAura(SPELL_WEAKENED_SOUL) && botAI->CanCastSpell("power word: shield", bot))
        return "power word: shield";

    if (left >= ANUBARAK_SWARM_FLOOR_HP)
        for (char const* hot : SWARM_HOTS)
            if (botAI->CanCastSpell(hot, bot))
                return hot;

    for (char const* instant : COLD_RESCUE_INSTANTS)
        if (botAI->CanCastSpell(instant, bot))
            return instant;

    if (bot->HasAuraState(AURA_STATE_SWIFTMEND) && botAI->CanCastSpell("swiftmend", bot))
        return "swiftmend";

    int64 const leftMs = left / ANUBARAK_SWARM_MIN_DRAIN * IN_MILLISECONDS;
    for (char const* heal : COLD_RESCUE_HEALS)
    {
        uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", heal)->Get();
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (info && static_cast<int64>(info->CalcCastTime(bot)) + ANUBARAK_COLD_RESCUE_MARGIN_MS < leftMs &&
            botAI->CanCastSpell(heal, bot))
            return heal;
    }

    return nullptr;
}

bool CastAnubarakSwarmFloor(PlayerbotAI* botAI)
{
    char const* heal = SwarmFloorHeal(botAI);
    return heal && botAI->CastSpell(heal, botAI->GetBot());
}

bool AnubarakAuraMasteryDue(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->getClass() != CLASS_PALADIN || !AnubarakSwarmHealing(botAI))
        return false;

    bool due = false;
    if (bot->GetAuraOfRankedSpell(SPELL_FROST_RESISTANCE_AURA_RANK_1, bot->GetGUID()) &&
        botAI->CanCastSpell("aura mastery", bot) && InToCInstance(bot))
    {
        uint32 const coldId = sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, bot);
        uint32 under = 0;
        ForEachListed(bot, ColdCarriers(bot), [&](Player* member)
        {
            Aura* cold = member->IsAlive() ? member->GetAura(coldId) : nullptr;
            AuraEffect* effect = cold ? cold->GetEffect(EFFECT_0) : nullptr;
            if (!effect || cold->GetMaxDuration() - cold->GetDuration() >= ANUBARAK_MASTERY_ROUND_MS)
                return false;

            if (static_cast<int64>(member->GetHealth()) < effect->GetAmount())
                ++under;

            return false;
        });

        due = under >= ANUBARAK_MASTERY_MIN_CARRIERS;
    }

    return due;
}

bool AnubarakDivinePleaDue(PlayerbotAI* botAI)
{
    if (!AnubarakManaWindow(botAI) || GetAnubarakPhase(botAI) == AnubarakPhase::Swarm)
        return false;

    Player* bot = botAI->GetBot();
    if (bot->getClass() != CLASS_PALADIN || !PlayerbotAI::IsHeal(bot) ||
        bot->GetPowerPct(POWER_MANA) >= ANUBARAK_PLEA_MANA_PCT || !botAI->CanCastSpell("divine plea", bot))
        return false;

    if (!InToCInstance(bot))
        return false;

    uint32 const cold = sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, bot);
    bool hurt = false;
    auto const check = [&](Player* member)
    {
        hurt = member->IsAlive() && member->GetHealthPct() < ANUBARAK_PLEA_SAFE_PCT &&
               (IsAnubarakTankPlayer(member) || member->HasAura(cold));
        return hurt;
    };
    ForEachListed(bot, TankPlayers(bot), check);
    if (!hurt)
        ForEachListed(bot, ColdCarriers(bot), check);

    return !hurt;
}

Player* GetAnubarakInnervateTarget(PlayerbotAI* botAI)
{
    if (!AnubarakManaWindow(botAI) || botAI->GetBot()->getClass() != CLASS_DRUID ||
        IsAnubarakTankPlayer(botAI->GetBot()))
        return nullptr;

    Player* bot = botAI->GetBot();
    Unit* low = botAI->GetAiObjectContext()->GetValue<Unit*>("healer low mana")->Get();
    Player* healer = low ? low->ToPlayer() : nullptr;
    if (!healer || healer->GetPowerPct(POWER_MANA) >= ANUBARAK_INNERVATE_MANA_PCT ||
        healer->GetPowerPct(POWER_MANA) >= bot->GetPowerPct(POWER_MANA) || botAI->HasAura("innervate", healer) ||
        !bot->IsWithinDistInMap(healer, botAI->GetRange("spell")) || !bot->IsWithinLOSInMap(healer))
        return nullptr;

    uint32 const spell = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", "innervate")->Get();
    return spell && !bot->GetSpellHistory()->HasCooldown(spell) ? healer : nullptr;
}

bool AnubarakInnervateHealerDue(PlayerbotAI* botAI) { return GetAnubarakInnervateTarget(botAI) != nullptr; }

bool AnubarakSelfInnervateHeld(PlayerbotAI* botAI)
{
    if (!AnubarakManaWindow(botAI) || botAI->GetBot()->getClass() != CLASS_DRUID)
        return false;

    if (IsAnubarakTankPlayer(botAI->GetBot()))
        return true;

    Unit* low = botAI->GetAiObjectContext()->GetValue<Unit*>("healer low mana")->Get();
    return low && low->GetPowerPct(POWER_MANA) < botAI->GetBot()->GetPowerPct(POWER_MANA);
}

static bool ManaReturnDue(PlayerbotAI* botAI, uint32 spellId)
{
    if (!AnubarakManaWindow(botAI))
        return false;

    Player* bot = botAI->GetBot();
    return PlayerbotAI::IsHeal(bot) && bot->GetPowerPct(POWER_MANA) <= ANUBARAK_MANA_RETURN_PCT &&
           ReadyInstant(bot, spellId);
}

bool AnubarakShadowfiendDue(PlayerbotAI* botAI) { return ManaReturnDue(botAI, SPELL_SHADOWFIEND); }

bool AnubarakManaTideDue(PlayerbotAI* botAI) { return ManaReturnDue(botAI, SPELL_MANA_TIDE_FIRST_RANK); }

bool AnubarakSwarmHealWasted(Player* target)
{
    return target && !IsAnubarakTankPlayer(target) &&
           !target->HasAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_PENETRATING_COLD, target));
}

bool AnubarakSwarmShieldsTank(Player* bot, Player* target)
{
    return bot->getClass() == CLASS_PRIEST && IsAnubarakTankPlayer(target) && !target->HasAura(SPELL_WEAKENED_SOUL);
}

bool GetAnubarakTankRescue(PlayerbotAI* botAI, AnubarakTankRescue& out)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || (bot->getClass() != CLASS_PALADIN && bot->getClass() != CLASS_PRIEST) || !bot->IsAlive() ||
        bot->HasAura(SPELL_MARK) || !AnubarakHeroic(bot) || !AnubarakEngaged(botAI) ||
        GetAnubarakPhase(botAI) != AnubarakPhase::Swarm)
        return false;

    out = AnubarakTankRescue();
    if (!InToCInstance(bot))
        return false;

    ForEachListed(bot, TankPlayers(bot), [&](Player* member)
    {
        if (!IsAnubarakTankPlayer(member) || !member->IsAlive() ||
            member->GetHealthPct() >= ANUBARAK_TANK_RESCUE_PCT ||
            (out.tank && member->GetHealthPct() >= out.tank->GetHealthPct()) ||
            member->HasAura(SPELL_PAIN_SUPPRESSION) || member->HasAura(SPELL_GUARDIAN_SPIRIT) ||
            !bot->IsWithinLOSInMap(member))
            return false;

        for (char const* spell : TANK_RESCUES)
        {
            if (!botAI->CanCastSpell(spell, member))
                continue;

            out.tank = member;
            out.spell = spell;
            break;
        }

        return false;
    });

    return out.tank != nullptr;
}

char const* GetAnubarakLust(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->getClass() != CLASS_SHAMAN || !bot->IsAlive() || bot->HasAura(SPELL_MARK) ||
        bot->HasAura(SPELL_LUST_SATED) || bot->HasAura(SPELL_LUST_EXHAUSTION) || !AnubarakEngaged(botAI) ||
        !AnubarakLustOpen(botAI))
        return nullptr;

    for (char const* lust : {"heroism", "bloodlust"})
        if (botAI->CanCastSpell(lust, bot))
            return lust;

    return nullptr;
}

char const* GetAnubarakManaTopUp(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    uint8 const cls = bot ? bot->getClass() : 0;
    if (!bot || (cls != CLASS_WARLOCK && cls != CLASS_MAGE) || !bot->IsAlive() || !AnubarakEngaged(botAI))
        return nullptr;

    AnubarakState const* state = StateOf(botAI);
    Creature* boss = state ? GetAnubarak(bot) : nullptr;
    bool const swarm = state && state->phaseValue == AnubarakPhase::Swarm;
    if (!boss || (!swarm && boss->GetHealthPct() > ANUBARAK_TOPUP_PCT))
        return nullptr;

    char const* spell = nullptr;
    if (!bot->HasAura(SPELL_MARK) && !IsAnubarakEscort(botAI) && !GetAnubarakDutySphere(bot))
    {
        float const mana = bot->GetPowerPct(POWER_MANA);
        bool const tap = cls == CLASS_WARLOCK &&
                         (swarm ? SwarmTapDue(botAI)
                                : mana < ANUBARAK_TOPUP_TAP_MANA_PCT &&
                                      bot->GetHealthPct() > ANUBARAK_TOPUP_TAP_HEALTH_PCT);
        if (tap && botAI->CanCastSpell("life tap", bot))
            spell = "life tap";
        else if (cls == CLASS_MAGE && state->phaseValue == AnubarakPhase::Submerged &&
                 mana < ANUBARAK_TOPUP_EVOCATION_MANA_PCT && botAI->CanCastSpell("evocation", bot))
            spell = "evocation";
    }

    return spell;
}

bool AnubarakManaTopUpDue(PlayerbotAI* botAI) { return GetAnubarakManaTopUp(botAI) != nullptr; }

void RefreshLightJudge(Player* bot, AnubarakState* state)
{
    Creature* boss = state && state->phaseValue == AnubarakPhase::Swarm ? GetAnubarak(bot) : nullptr;
    if (!boss)
        return;

    uint32 const now = getMSTime();
    if (!state->lightMemoValid || state->lightMemoMs != now)
    {
        state->lightMemoValid = true;
        state->lightMemoMs = now;
        Aura const* light = boss->GetAura(SPELL_JUDGEMENT_OF_LIGHT);
        bool const due = !light || light->GetDuration() < ANUBARAK_LIGHT_REFRESH_MS;
        Player* holder = ObjectAccessor::GetPlayer(*bot, state->lightJudge);
        if (!due)
            state->lightDue = false;
        else if (!state->lightDue || !holder || !CanJudgeLight(holder, boss))
        {
            state->lightDue = true;
            Player* best = nullptr;
            float bestMana = 0.0f;
            ForEachGroupMember(bot, [&](Player* member)
            {
                float const mana = member->GetPowerPct(POWER_MANA) -
                                   (PlayerbotAI::IsHeal(member) ? ANUBARAK_LIGHT_HEALER_MANA_HANDICAP : 0.0f);
                if (CanJudgeLight(member, boss) && (!best || mana > bestMana))
                {
                    best = member;
                    bestMana = mana;
                }

                return false;
            });

            state->lightJudge = best ? best->GetGUID() : ObjectGuid::Empty;
        }
    }
}

Player* GetAnubarakLightJudge(Player* bot)
{
    AnubarakState const* state = bot ? StateOf(GET_PLAYERBOT_AI(bot)) : nullptr;
    Creature* boss = state && state->phaseValue == AnubarakPhase::Swarm ? GetAnubarak(bot) : nullptr;
    if (!boss)
        return nullptr;

    return state->lightJudge.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*bot, state->lightJudge);
}

bool AnubarakLightJudgeDue(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    AnubarakState const* state = bot && GetAnubarakLightJudge(bot) == bot ? StateOf(botAI) : nullptr;
    return state && state->lightDue;
}

bool AnubarakSwarmLightHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return bot && bot->getClass() == CLASS_PALADIN && AnubarakLeechingSwarmActive(botAI);
}

bool AnubarakSwarmJudgementHeld(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    Creature* boss = bot && bot->getClass() == CLASS_PALADIN && AnubarakLeechingSwarmActive(botAI) ? GetAnubarak(bot)
                                                                                                    : nullptr;
    return boss && boss->HasAura(SPELL_JUDGEMENT_OF_LIGHT, bot->GetGUID());
}

bool AnubarakHealingStreamDue(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->getClass() != CLASS_SHAMAN || !bot->IsAlive() || bot->HasAura(SPELL_MARK) ||
        !AnubarakEngaged(botAI) || !AnubarakLeechingSwarmActive(botAI))
        return false;

    Creature* totem = bot->GetMap()->GetCreature(bot->m_SummonSlot[SUMMON_SLOT_TOTEM_WATER]);
    if (!totem || !totem->IsAlive())
        return true;

    uint32 const spell = totem->GetUInt32Value(UNIT_CREATED_BY_SPELL);
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spell);
    uint32 const first = info ? info->GetFirstRankSpell()->Id : 0;
    return first != SPELL_HEALING_STREAM_FIRST_RANK && first != SPELL_MANA_TIDE_FIRST_RANK;
}

void RefreshSwarmHeals(PlayerbotAI* botAI, AnubarakState* state) { RefreshColdHeals(botAI, state); }
}
