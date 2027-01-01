/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RaidPredictiveHealing.h"
#include "AiObjectContext.h"
#include "Creature.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <string_view>
#include <tuple>
#include <utility>

namespace PredictiveHealing
{
namespace
{
constexpr uint32 PREDICT_MS = 50;
constexpr uint32 FORECAST_MS = 3500;
constexpr float HIT_REACH = 3.0f;
constexpr float RESIST_SPREAD = 0.2f;
constexpr float RESIST_STEPS = 10.0f;

constexpr uint32 AHEAD_LAND_MS = 300;
constexpr uint32 AHEAD_LATER_MS = 200;
constexpr uint32 AHEAD_HOLD_MS = 400;
constexpr uint32 AHEAD_EARLY_MS = 100;
constexpr float AHEAD_ROOM = 0.7f;
constexpr uint32 AHEAD_STALL_MS = 500;
constexpr uint32 LET_GO_MS = 200;
constexpr float LET_GO_PCT = 90.0f;
constexpr uint32 PUSHBACK_MS = 500;

constexpr uint32 SPIKE_MS = 2500;
constexpr uint32 REACT_MS = 150;
constexpr uint32 BREAK_FROM_MS = 300;
constexpr float UNREAD_HEAL_PCT = 15.0f;
constexpr float SHIELD_COEFFICIENT = 0.8068f;
constexpr uint32 ICON_BORROWED_TIME = 2899;
constexpr uint32 TWIN_DISCIPLINES_FLAG = 0x400000;

constexpr uint32 SPELL_BEACON_OF_LIGHT = 53563;
constexpr uint32 SPELL_LIGHTS_BEACON = 53651;
constexpr uint32 SPELL_WEAKENED_SOUL = 6788;
constexpr uint32 SPELL_GUARDIAN_SPIRIT = 47788;
constexpr uint32 SPELL_ANTI_MAGIC_SHELL = 48707;
constexpr uint32 SPELL_ANTI_MAGIC_ZONE = 50461;
constexpr uint32 SWIFTMEND_HOTS = 0x50;

constexpr char const* AHEAD_HEALS[] = {"holy light", "greater heal", "healing wave", "nourish"};
constexpr char const* SHIELD = "power word: shield";
constexpr char const* SWIFTMEND = "swiftmend";
constexpr char const* PENANCE = "penance";
constexpr char const* SPIKE_HEALS[] = {"holy shock",   SWIFTMEND,       "riptide",      PENANCE,
                                       SHIELD,         "holy light",    "greater heal", "healing wave",
                                       "nourish",      "flash heal",    "lesser healing wave", "flash of light"};

struct Fall
{
    bool found = false;
    TankHit hit;
    int64 left = 0;
};

struct SpikeOption
{
    uint32 spell = 0;
    HealGain gain;
    int64 left = 0;
    bool instant = false;
    bool breaks = false;
    float brokenPct = 0.0f;
};

Player* LivePlayer(Player* bot, ObjectGuid const& guid)
{
    Player* player = guid ? ObjectAccessor::GetPlayer(*bot, guid) : nullptr;
    return player && player->IsAlive() ? player : nullptr;
}

Spell* Preparing(Player* member)
{
    Spell* spell = member->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    return spell && spell->getState() == SPELL_STATE_PREPARING ? spell : nullptr;
}

uint32 CastLeftMs(Spell* spell) { return static_cast<uint32>(std::max(0, spell->GetCastTimeRemaining())); }

Player* HealTarget(Spell* cast)
{
    if (!cast || !cast->m_spellInfo->HasEffect(SPELL_EFFECT_HEAL))
        return nullptr;

    Unit* target = ObjectAccessor::GetUnit(*cast->GetCaster(), cast->m_targets.GetUnitTargetGUID());
    return target ? target->ToPlayer() : nullptr;
}

bool Resurrects(Spell* cast)
{
    return cast->m_spellInfo->HasEffect(SPELL_EFFECT_RESURRECT) ||
           cast->m_spellInfo->HasEffect(SPELL_EFFECT_RESURRECT_NEW);
}

bool CanHeal(Fight const& fight, Player* healer)
{
    return healer->IsAlive() && !healer->GetVehicle() && !healer->HasUnitState(UNIT_STATE_LOST_CONTROL) &&
           !healer->HasUnitFlag(UNIT_FLAG_SILENCED) && !(fight.busy && fight.busy(healer));
}

SpellInfo const* ReadyHeal(Fight const& fight, Player* healer, char const* name)
{
    PlayerbotAI* ai = GET_PLAYERBOT_AI(healer);
    uint32 const id = ai ? ai->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get() : 0;
    SpellInfo const* info = id ? sSpellMgr->GetSpellInfo(id) : nullptr;
    if (!info || !healer->HasSpell(id) || healer->GetSpellHistory()->HasCooldown(id) ||
        info->CheckShapeshift(healer->GetShapeshiftForm()) != SPELL_CAST_OK ||
        (info->PowerType < static_cast<uint32>(MAX_POWERS) &&
         static_cast<int32>(healer->GetPower(Powers(info->PowerType))) <
             info->CalcPowerCost(healer, info->GetSchoolMask())) ||
        (fight.spellHeld && fight.spellHeld(healer, id)))
        return nullptr;

    return info;
}

std::vector<TankAbsorb> AbsorbsOn(Player* tank)
{
    std::vector<TankAbsorb> absorbs;
    for (AuraEffect const* shield : tank->GetAuraEffectsByType(SPELL_AURA_SCHOOL_ABSORB))
    {
        if (shield->GetAmount() <= 0)
            continue;

        TankAbsorb absorb{static_cast<uint32>(shield->GetMiscValue()), static_cast<uint32>(shield->GetAmount())};
        if (shield->GetId() == SPELL_ANTI_MAGIC_SHELL || shield->GetId() == SPELL_ANTI_MAGIC_ZONE)
            absorb.pctOfHit =
                std::clamp(shield->GetSpellInfo()->Effects[EFFECT_0].CalcValue(shield->GetCaster()), 0, 100);

        if (int32 const leftMs = shield->GetBase()->GetDuration(); leftMs >= 0)
            absorb.lastsMs = static_cast<uint32>(leftMs);

        absorbs.push_back(absorb);
    }

    return absorbs;
}

uint32 SoakHit(std::vector<TankAbsorb>& absorbs, TankHit& hit)
{
    uint32 left = hit.size;
    for (TankAbsorb& absorb : absorbs)
    {
        if (!(absorb.schools & hit.schools) || absorb.lastsMs < hit.inMs)
            continue;

        uint32 const soaked = std::min(absorb.amount, CalculatePct(left, absorb.pctOfHit));
        absorb.amount -= soaked;
        left -= soaked;
        if (absorb.pctOfHit < 100)
            hit.size -= soaked;
    }

    return left;
}

uint32 SwingSize(Unit* unit, Player* tank, WeaponAttackType hand)
{
    uint16 const field = hand == OFF_ATTACK ? UNIT_FIELD_MAXOFFHANDDAMAGE : UNIT_FIELD_MAXDAMAGE;
    uint32 const most = static_cast<uint32>(unit->GetFloatValue(field));
    SpellSchoolMask const schools = unit->GetMeleeDamageSchoolMask(hand);
    uint32 const armored = Unit::IsDamageReducedByArmor(schools)
                               ? Unit::CalcArmorReducedDamage(unit, tank, most, nullptr, 0, hand)
                               : most;
    return static_cast<uint32>(
        armored * tank->GetTotalAuraMultiplierByMiscMask(SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN, schools));
}

uint32 CastSize(Unit* caster, Player* tank, SpellInfo const* info)
{
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
    {
        SpellEffectInfo const& effect = info->Effects[i];
        if (effect.Effect == SPELL_EFFECT_WEAPON_PERCENT_DAMAGE)
            return static_cast<uint32>(SwingSize(caster, tank, BASE_ATTACK) * effect.CalcValue(caster) / 100.0f);

        if (effect.Effect != SPELL_EFFECT_SCHOOL_DAMAGE)
            continue;

        uint32 const most = static_cast<uint32>(std::max(effect.BasePoints + effect.DieSides, 0));
        uint32 const done = caster->SpellDamageBonusDone(tank, info, most, SPELL_DIRECT_DAMAGE, i);
        uint32 const taken = tank->SpellDamageBonusTaken(caster, info, done, SPELL_DIRECT_DAMAGE);
        if (Unit::IsDamageReducedByArmor(info->GetSchoolMask(), info))
            return Unit::CalcArmorReducedDamage(caster, tank, taken, info);

        float const resist = Unit::GetEffectiveResistChance(caster, info->GetSchoolMask(), tank);
        float const least = std::max(std::floor((resist - RESIST_SPREAD) * RESIST_STEPS) + 1.0f, 0.0f) / RESIST_STEPS;
        return static_cast<uint32>(static_cast<float>(taken) * (1.0f - least));
    }

    return 0;
}

float QueuedSwingFactor(Creature* unit)
{
    Spell* queued = unit->GetCurrentSpell(CURRENT_MELEE_SPELL);
    if (queued)
        for (SpellEffectInfo const& effect : queued->m_spellInfo->Effects)
            if (effect.Effect == SPELL_EFFECT_WEAPON_PERCENT_DAMAGE)
                return effect.CalcValue(unit) / 100.0f;

    return 1.0f;
}

bool RestartsSwing(Spell* cast)
{
    return cast->getState() == SPELL_STATE_PREPARING && cast->IsAutoActionResetSpell() &&
           !cast->GetSpellInfo()->HasAttribute(SPELL_ATTR2_DO_NOT_RESET_COMBAT_TIMERS);
}

uint32 NextSwingMs(Creature* unit, uint32 period, WeaponAttackType hand)
{
    uint32 inMs = static_cast<uint32>(std::max(0, static_cast<int32>(unit->getAttackTimer(hand))));
    for (CurrentSpellTypes const slot : {CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL})
        if (Spell* cast = unit->GetCurrentSpell(slot))
            inMs = std::max(inMs, CastLeftMs(cast) + (RestartsSwing(cast) ? period : 0));

    return inMs;
}

void AddHandSwings(TankForecast& forecast, Attacker const& attacker, Player* tank, WeaponAttackType hand)
{
    Creature* unit = attacker.unit;
    uint32 const period =
        static_cast<uint32>(unit->GetFloatValue(static_cast<uint16>(UNIT_FIELD_BASEATTACKTIME) + hand));
    uint32 const inMs = NextSwingMs(unit, period, hand);
    if (inMs > FORECAST_MS)
        return;

    uint32 const size = SwingSize(unit, tank, hand);
    uint32 const schools = unit->GetMeleeDamageSchoolMask(hand);
    float const queued = hand == BASE_ATTACK ? QueuedSwingFactor(unit) : 1.0f;
    forecast.hits.push_back({inMs, static_cast<uint32>(size * queued), schools, false, period});

    uint32 const share = static_cast<uint32>(size * attacker.laterShare);
    if (!period || !share)
        return;

    for (uint32 at = inMs + period; at <= FORECAST_MS; at += period)
        forecast.hits.push_back({at, share, schools, true});
}

void AddSwings(TankForecast& forecast, Attacker const& attacker, Player* tank)
{
    Creature* unit = attacker.unit;
    if (!unit || !unit->IsAlive() || unit->GetVictim() != tank || unit->HasReactState(REACT_PASSIVE) ||
        unit->HasUnitState(UNIT_STATE_STUNNED) || !unit->IsWithinMeleeRange(tank, HIT_REACH))
        return;

    AddHandSwings(forecast, attacker, tank, BASE_ATTACK);
    if (unit->HasOffhandWeaponForAttack())
        AddHandSwings(forecast, attacker, tank, OFF_ATTACK);
}

uint32 HealAmount(Player* healer, SpellInfo const* info, Player* target)
{
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
    {
        if (info->Effects[i].Effect != SPELL_EFFECT_HEAL)
            continue;

        int32 const base = info->Effects[i].CalcValue(healer);
        if (base <= 1)
            break;

        uint32 const done = healer->SpellHealingBonusDone(target, info, static_cast<uint32>(base), HEAL, i);
        return target->SpellHealingBonusTaken(healer, info, done, HEAL);
    }

    return static_cast<uint32>(target->GetMaxHealth() * UNREAD_HEAL_PCT / 100.0f);
}

uint32 ShieldAmount(Player* healer, SpellInfo const* info, uint8 effect)
{
    float coefficient = SHIELD_COEFFICIENT;
    if (AuraEffect const* borrowed = healer->GetDummyAuraEffect(SPELLFAMILY_PRIEST, ICON_BORROWED_TIME, EFFECT_1))
        coefficient += borrowed->GetAmount() / 100.0f;

    float const bonus = coefficient * healer->SpellBaseHealingBonusDone(info->GetSchoolMask());
    float amount = info->Effects[effect].CalcValue(healer) +
                   healer->ApplyEffectModifiers(info, effect, bonus) * healer->CalculateLevelPenalty(info);
    if (AuraEffect const* twin = healer->GetAuraEffect(SPELL_AURA_ADD_PCT_MODIFIER, SPELLFAMILY_PRIEST,
                                                       TWIN_DISCIPLINES_FLAG, 0, 0, healer->GetGUID()))
        AddPct(amount, twin->GetAmount());

    AddPct(amount, healer->GetMaxPositiveAuraModifier(SPELL_AURA_MOD_HEALING_DONE_PERCENT));
    return static_cast<uint32>(std::max(amount, 0.0f));
}

HealGain GainFrom(Player* healer, SpellInfo const* info, Player* target, uint32 inMs)
{
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
        if (info->Effects[i].ApplyAuraName == SPELL_AURA_SCHOOL_ABSORB)
            return {inMs, ShieldAmount(healer, info, i), static_cast<uint32>(info->Effects[i].MiscValue)};

    return {inMs, HealAmount(healer, info, target)};
}

bool Helps(Player* healer, Player* target, Player* tank)
{
    return target == tank || BeaconCopies(healer, target, tank);
}

void AddGain(Prediction& prediction, Player* healer, Player* target, HealGain const& gain)
{
    for (TankForecast& forecast : prediction.forecast)
        if (Player* tank = LivePlayer(healer, forecast.tank); tank && Helps(healer, target, tank))
            forecast.gains.push_back(gain);
}

void BuildForecast(Prediction& prediction, Fight const& fight)
{
    prediction.forecast.clear();
    for (Player* tank : fight.tanks)
    {
        TankForecast forecast;
        forecast.tank = tank->GetGUID();
        forecast.health = tank->GetHealth();
        forecast.maxHealth = std::max<uint32>(tank->GetMaxHealth(), 1);
        forecast.absorbs = AbsorbsOn(tank);
        for (Attacker const& attacker : fight.attackers)
            AddSwings(forecast, attacker, tank);

        for (CastHit const& cast : fight.casts)
            if (cast.tank == forecast.tank && cast.hit.inMs <= FORECAST_MS)
                forecast.hits.push_back(cast.hit);

        std::sort(forecast.hits.begin(), forecast.hits.end(),
                  [](TankHit const& a, TankHit const& b) { return a.inMs < b.inMs; });
        prediction.forecast.push_back(std::move(forecast));
    }

    for (Player* member : fight.members)
    {
        Spell* spell = Preparing(member);
        if (Player* healed = HealTarget(spell))
            AddGain(prediction, member, healed, GainFrom(member, spell->m_spellInfo, healed, CastLeftMs(spell)));
    }
}

template <typename Stops>
int64 PlayForecast(TankForecast const& forecast, uint32 untilMs, bool laterToo, Stops const& stops)
{
    std::vector<HealGain> gains = forecast.gains;
    std::sort(gains.begin(), gains.end(), [](HealGain const& a, HealGain const& b) { return a.inMs < b.inMs; });
    std::vector<TankAbsorb> absorbs = forecast.absorbs;
    int64 health = forecast.health;
    auto gain = gains.begin();
    auto const healUntil = [&](uint32 atMs)
    {
        for (; gain != gains.end() && gain->inMs <= atMs; ++gain)
        {
            if (gain->absorbSchools)
                absorbs.push_back({gain->absorbSchools, gain->amount});
            else
                health = std::min<int64>(forecast.maxHealth, health + gain->amount);
        }
    };
    for (TankHit hit : forecast.hits)
    {
        if (hit.inMs > untilMs)
            break;

        if (hit.later && !laterToo)
            continue;

        healUntil(hit.inMs);
        health -= SoakHit(absorbs, hit);
        if (stops(hit, health))
            return health;
    }

    healUntil(untilMs);
    return health;
}

Fall FirstUnder(TankForecast const& forecast, uint32 untilMs, int64 limit, bool laterToo = false, int64 afterMs = -1)
{
    Fall fall;
    PlayForecast(forecast, untilMs, laterToo,
                 [&](TankHit const& hit, int64 health)
                 {
                     if (health > limit || static_cast<int64>(hit.inMs) <= afterMs)
                         return false;

                     fall = {true, hit, health};
                     return true;
                 });
    return fall;
}

uint32 NextHitMs(TankForecast const& forecast, uint32 afterMs)
{
    uint32 next = std::numeric_limits<uint32>::max();
    for (TankHit const& hit : forecast.hits)
    {
        if (hit.inMs > afterMs)
            next = std::min(next, hit.inMs);
        else if (hit.everyMs)
            next = std::min(next, hit.inMs + ((afterMs - hit.inMs) / hit.everyMs + 1) * hit.everyMs);
    }

    return next;
}

bool Answered(TankForecast const& forecast, Fall const& fall, uint32 readyMs, int64 floor)
{
    uint32 const nextMs = NextHitMs(forecast, std::max(readyMs, fall.hit.inMs + AHEAD_LAND_MS));
    return PlayForecast(forecast, nextMs - 1, true, [](TankHit const&, int64 health) { return health <= 0; }) > floor;
}

Fall FallToAnswer(TankForecast const& forecast, uint32 readyMs, int64 floor)
{
    uint32 const untilMs = forecast.hits.front().inMs + readyMs + AHEAD_LATER_MS;
    Fall fall = FirstUnder(forecast, untilMs, floor, true);
    while (fall.found && Answered(forecast, fall, readyMs, floor))
        fall = FirstUnder(forecast, untilMs, floor, true, fall.hit.inMs);

    return fall;
}

bool HealsTank(Prediction const& prediction, Player* healer, Spell* cast)
{
    Player* healed = HealTarget(cast);
    return healed && std::any_of(prediction.forecast.begin(), prediction.forecast.end(),
                                 [&](TankForecast const& forecast)
                                 {
                                     Player* tank = LivePlayer(healer, forecast.tank);
                                     return tank && Helps(healer, healed, tank);
                                 });
}

bool IsDying(Fight const& fight, Player* member)
{
    return fight.dying ? fight.dying(member) : member->GetHealthPct() < sPlayerbotAIConfig.CriticalHealth;
}

bool MayBreak(Prediction const& prediction, Fight const& fight, Player* healer, Spell* cast)
{
    if (!cast || CastLeftMs(cast) < BREAK_FROM_MS || HealsTank(prediction, healer, cast) || Resurrects(cast))
        return false;

    Player* healed = HealTarget(cast);
    return !healed || !healed->IsAlive() || !IsDying(fight, healed);
}

bool CanAnswer(Fight const& fight, Player* healer, std::string_view name, SpellInfo const* info, Player* tank,
               TankForecast const& forecast)
{
    if (name == SHIELD)
        return !tank->HasAura(SPELL_WEAKENED_SOUL) &&
               std::none_of(forecast.gains.begin(), forecast.gains.end(),
                            [](HealGain const& gain) { return gain.absorbSchools != 0; });

    if (name == SWIFTMEND)
        return tank->GetAuraEffect(SPELL_AURA_PERIODIC_HEAL, SPELLFAMILY_DRUID, SWIFTMEND_HOTS, 0, 0) != nullptr;

    bool const still = name == PENANCE || info->CalcCastTime(healer) > 0;
    return !still || (!healer->isMoving() && !(fight.instantsOnly && fight.instantsOnly(healer)));
}

int64 LeftAfter(TankForecast const& forecast, uint32 atMs)
{
    return PlayForecast(forecast, atMs, false, [](TankHit const&, int64) { return false; });
}

bool OptionFor(Prediction const& prediction, Fight const& fight, Player* healer, Player* tank,
               TankForecast const& forecast, Fall const& fall, bool breaks, SpikeOption& best)
{
    if (!CanHeal(fight, healer) || !InHealReach(healer, tank))
        return false;

    uint32 busyMs = 0;
    Spell* cast = Preparing(healer);
    if (cast)
        busyMs = CastLeftMs(cast);
    else if (Spell* channel = healer->GetCurrentSpell(CURRENT_CHANNELED_SPELL))
        busyMs = CastLeftMs(channel);

    if (breaks && !MayBreak(prediction, fight, healer, cast))
        return false;

    Player* const healed = breaks ? HealTarget(cast) : nullptr;
    int64 const bare = LeftAfter(forecast, fall.hit.inMs);
    TankForecast answered = forecast;
    answered.gains.emplace_back();
    best = {};
    for (char const* name : SPIKE_HEALS)
    {
        SpellInfo const* info = ReadyHeal(fight, healer, name);
        if (!info || !CanAnswer(fight, healer, name, info, tank, forecast))
            continue;

        uint32 const castMs = info->IsChanneled() ? 0 : info->CalcCastTime(healer);
        uint32 const lockMs =
            breaks ? 0 : std::max(busyMs, healer->GetSpellHistory()->GetRemainingGlobalCooldown(info));
        uint32 const landMs = lockMs + REACT_MS + castMs;
        if (landMs >= fall.hit.inMs || (best.spell && best.instant && castMs))
            continue;

        answered.gains.back() = GainFrom(healer, info, tank, landMs);
        SpikeOption const option{info->Id, answered.gains.back(), LeftAfter(answered, fall.hit.inMs), !castMs, breaks};
        if (option.left <= bare || (best.spell && best.instant == option.instant && best.left >= option.left))
            continue;

        best = option;
    }

    if (breaks)
        best.brokenPct = healed && healed->IsAlive() ? healed->GetHealthPct() : 100.0f;

    return best.spell != 0;
}

void AnswerSpike(Prediction& prediction, Fight const& fight, Player* bot, TankForecast& forecast,
                 std::unordered_map<ObjectGuid, SpikeAnswer>& answers)
{
    Player* tank = LivePlayer(bot, forecast.tank);
    if (!tank || tank->HasAura(SPELL_GUARDIAN_SPIRIT))
        return;

    Fall fall = FirstUnder(forecast, SPIKE_MS, 0);
    if (!fall.found)
        return;

    for (bool const breaks : {false, true})
        while (fall.found)
        {
            Player* pick = nullptr;
            SpikeOption picked;
            auto const rank = [&](Player* healer, SpikeOption const& option)
            {
                auto const itr = prediction.spikes.find(healer->GetGUID());
                return std::make_tuple(-option.brokenPct,
                                       itr == prediction.spikes.end() || itr->second.tank != forecast.tank,
                                       !option.instant, option.gain.inMs, healer->GetGUID());
            };
            for (Healer const& healer : fight.healers)
            {
                SpikeOption option;
                if (answers.count(healer.player->GetGUID()) ||
                    !OptionFor(prediction, fight, healer.player, tank, forecast, fall, breaks, option) ||
                    (pick && rank(pick, picked) < rank(healer.player, option)))
                    continue;

                pick = healer.player;
                picked = option;
            }

            if (!pick)
                break;

            if (picked.breaks)
                pick->InterruptSpell(CURRENT_GENERIC_SPELL);

            answers[pick->GetGUID()] = {forecast.tank, picked.spell};
            AddGain(prediction, pick, tank, picked.gain);
            fall = FirstUnder(forecast, SPIKE_MS, 0);
        }
}

void AssignSpikes(Prediction& prediction, Fight const& fight, Player* bot)
{
    std::unordered_map<ObjectGuid, SpikeAnswer> answers;
    std::vector<std::pair<uint32, size_t>> order;
    for (size_t i = 0; i < prediction.forecast.size(); ++i)
    {
        Fall const fall = FirstUnder(prediction.forecast[i], SPIKE_MS, 0);
        if (fall.found)
            order.emplace_back(fall.hit.inMs, i);
    }

    std::sort(order.begin(), order.end());
    for (auto const& entry : order)
        AnswerSpike(prediction, fight, bot, prediction.forecast[entry.second], answers);

    prediction.spikes.swap(answers);
}

SpellInfo const* AheadHeal(Fight const& fight, Player* healer)
{
    for (char const* name : AHEAD_HEALS)
        if (SpellInfo const* info = ReadyHeal(fight, healer, name))
            return info;

    return nullptr;
}

Player* AheadTarget(Prediction const& prediction, Fight const& fight, Player* healer, Player* tank)
{
    if (!HoldsBeacon(healer, tank))
        return InHealReach(healer, tank) ? tank : nullptr;

    if (Player* feed = fight.beaconFeed ? fight.beaconFeed(healer) : nullptr;
        feed && BeaconCopies(healer, feed, tank))
        return feed;

    Player* lowest = nullptr;
    for (TankForecast const& forecast : prediction.forecast)
        if (Player* other = LivePlayer(healer, forecast.tank);
            other && other != tank && (!lowest || other->GetHealthPct() < lowest->GetHealthPct()) &&
            InHealReach(healer, other) && BeaconCopies(healer, other, tank))
            lowest = other;

    return lowest ? lowest : InHealReach(healer, tank) ? tank : nullptr;
}

std::vector<Player*> DyingMembers(Fight const& fight)
{
    std::vector<Player*> dying;
    for (Player* member : fight.members)
        if (fight.dying && fight.dying(member) &&
            std::none_of(fight.members.begin(), fight.members.end(),
                         [member](Player* healer) { return HealTarget(Preparing(healer)) == member; }))
            dying.push_back(member);

    return dying;
}

bool YieldsToDying(Prediction const& prediction, Player* healer, std::vector<Player*>& dying)
{
    auto const itr = std::find_if(dying.begin(), dying.end(),
                                  [healer](Player* member) { return InHealReach(healer, member); });
    if (itr == dying.end() ||
        std::any_of(prediction.forecast.begin(), prediction.forecast.end(), [](TankForecast const& forecast)
                    { return FirstUnder(forecast, FORECAST_MS, 0).found; }))
        return false;

    dying.erase(itr);
    return true;
}

uint32 GainsBy(TankForecast const& forecast, uint32 atMs)
{
    uint32 sum = 0;
    for (HealGain const& gain : forecast.gains)
        if (gain.inMs <= atMs && !gain.absorbSchools)
            sum += gain.amount;

    return sum;
}

void PlanAhead(Prediction& prediction, Fight const& fight, Player* healer,
               std::unordered_map<ObjectGuid, HealAhead> const& before, std::vector<Player*>& dying, uint32 now)
{
    SpellInfo const* info = CanHeal(fight, healer) && !healer->isMoving() &&
                                    !healer->GetCurrentSpell(CURRENT_GENERIC_SPELL) &&
                                    !healer->GetCurrentSpell(CURRENT_CHANNELED_SPELL)
                                ? AheadHeal(fight, healer)
                                : nullptr;
    if (!info || YieldsToDying(prediction, healer, dying))
        return;

    uint32 const castMs = info->CalcCastTime(healer);
    uint32 const lockMs = healer->GetSpellHistory()->GetRemainingGlobalCooldown(info);
    uint32 const readyMs = lockMs + castMs;
    HealAhead plan;
    bool planFollowed = false;
    uint32 startIn = 0;
    uint32 amount = 0;
    for (TankForecast const& forecast : prediction.forecast)
    {
        Player* tank = LivePlayer(healer, forecast.tank);
        Player* target = tank && !forecast.hits.empty() ? AheadTarget(prediction, fight, healer, tank) : nullptr;
        if (!target)
            continue;

        int64 const floor = static_cast<int64>(forecast.maxHealth * fight.floorPct / 100.0f);
        Fall const fall = FallToAnswer(forecast, readyMs, floor);
        int32 const leftPct = static_cast<int32>(fall.left * 100 / forecast.maxHealth);
        bool const followed = std::any_of(forecast.gains.begin(), forecast.gains.end(),
                                          [&](HealGain const& gain) { return gain.inMs > fall.hit.inMs; });
        if (!fall.found ||
            (plan.spell && std::make_tuple(followed, leftPct) >= std::make_tuple(planFollowed, plan.leftPct)))
            continue;

        planFollowed = followed;
        amount = HealAmount(healer, info, target);
        bool const room =
            forecast.health + GainsBy(forecast, readyMs) + amount * AHEAD_ROOM <= forecast.maxHealth;
        startIn = room || fall.hit.inMs + AHEAD_LAND_MS <= castMs ? 0 : fall.hit.inMs + AHEAD_LAND_MS - castMs;
        plan.tank = forecast.tank;
        plan.target = target->GetGUID();
        plan.spell = info->Id;
        plan.startMs = now + startIn;
        plan.leftPct = leftPct;
    }

    if (!plan.spell)
        return;

    if (!lockMs && startIn <= AHEAD_EARLY_MS)
    {
        auto const last = before.find(healer->GetGUID());
        plan.dueMs = last != before.end() && last->second.dueMs ? last->second.dueMs : now;
    }

    prediction.aheads[healer->GetGUID()] = plan;
    bool const stalled = plan.dueMs && getMSTimeDiff(plan.dueMs, now) > AHEAD_STALL_MS;
    if (Player* target = stalled ? nullptr : LivePlayer(healer, plan.target))
        AddGain(prediction, healer, target, {std::max(startIn, lockMs) + castMs, amount});
}

bool IsSameCast(HealAhead const& ahead, Spell* spell)
{
    return spell && spell == ahead.cast && spell->m_spellInfo->Id == ahead.spell &&
           CastLeftMs(spell) <= ahead.leftMs + PUSHBACK_MS;
}

bool SpareAhead(Prediction const& prediction, Player* healer, Player* target, uint32 leftMs)
{
    if (!target || target->GetHealthPct() < LET_GO_PCT)
        return false;

    return std::none_of(prediction.forecast.begin(), prediction.forecast.end(),
                        [&](TankForecast const& forecast)
                        {
                            Player* tank = LivePlayer(healer, forecast.tank);
                            return tank && Helps(healer, target, tank) &&
                                   (tank->GetHealthPct() < LET_GO_PCT ||
                                    (!forecast.hits.empty() && forecast.hits.front().inMs <= leftMs));
                        });
}

void FollowAheads(Prediction& prediction, Player* bot)
{
    for (auto itr = prediction.aheadCasts.begin(); itr != prediction.aheadCasts.end();)
    {
        HealAhead& cast = itr->second;
        Player* healer = LivePlayer(bot, itr->first);
        Spell* spell = healer ? Preparing(healer) : nullptr;
        if (!IsSameCast(cast, spell))
        {
            itr = prediction.aheadCasts.erase(itr);
            continue;
        }

        cast.leftMs = CastLeftMs(spell);
        Unit* target = ObjectAccessor::GetUnit(*healer, spell->m_targets.GetUnitTargetGUID());
        if (cast.leftMs > LET_GO_MS ||
            !SpareAhead(prediction, healer, target ? target->ToPlayer() : nullptr, cast.leftMs))
        {
            ++itr;
            continue;
        }

        healer->InterruptSpell(CURRENT_GENERIC_SPELL);
        itr = prediction.aheadCasts.erase(itr);
    }
}
}

bool InHealReach(Player* healer, Player* member)
{
    return member == healer || (healer->GetExactDist2d(member) <= sPlayerbotAIConfig.HealDistance &&
                                healer->IsWithinLOSInMap(member));
}

bool HoldsBeacon(Player* healer, Player* member)
{
    return healer->getClass() == CLASS_PALADIN && member->HasAura(SPELL_BEACON_OF_LIGHT, healer->GetGUID());
}

bool BeaconCopies(Player* healer, Player* healed, Player* tank)
{
    return HoldsBeacon(healer, tank) && healed->HasAura(SPELL_LIGHTS_BEACON, tank->GetGUID()) &&
           healer->IsWithinCombatRange(tank, BEACON_RANGE) && healer->IsWithinLOSInMap(tank);
}

void AddCast(Fight& fight, Unit* caster, Player* tank, SpellInfo const* info, uint32 inMs)
{
    if (uint32 const size = CastSize(caster, tank, info))
        fight.casts.push_back({tank->GetGUID(), {inMs, size, info->GetSchoolMask()}});
}

bool BeginRun(Prediction& prediction, uint32 now)
{
    if (prediction.ran && getMSTimeDiff(prediction.ranMs, now) < PREDICT_MS)
        return false;

    prediction.ran = true;
    prediction.ranMs = now;
    return true;
}

void Run(Prediction& prediction, Player* bot, Fight const& fight, uint32 now)
{
    BuildForecast(prediction, fight);
    FollowAheads(prediction, bot);
    AssignSpikes(prediction, fight, bot);

    std::unordered_map<ObjectGuid, HealAhead> before;
    before.swap(prediction.aheads);
    std::vector<Player*> dying = DyingMembers(fight);
    for (Healer const& healer : fight.healers)
        if (healer.ahead && !prediction.spikes.count(healer.player->GetGUID()))
            PlanAhead(prediction, fight, healer.player, before, dying, now);
}

void Stop(Prediction& prediction)
{
    prediction.forecast.clear();
    prediction.aheads.clear();
    prediction.aheadCasts.clear();
    prediction.spikes.clear();
}

HealAhead const* DueAhead(Prediction const& prediction, Player* healer, bool& hold)
{
    auto const itr = prediction.aheads.find(healer->GetGUID());
    if (itr == prediction.aheads.end())
        return nullptr;

    int32 const leftMs = static_cast<int32>(itr->second.startMs - getMSTime());
    hold = leftMs > static_cast<int32>(AHEAD_EARLY_MS);
    return leftMs > static_cast<int32>(AHEAD_HOLD_MS) ? nullptr : &itr->second;
}

bool CastAhead(PlayerbotAI* botAI, HealAhead const& plan, Player* target)
{
    if (!botAI->CanCastSpell(plan.spell, target) || !botAI->CastSpell(plan.spell, target))
        return false;

    botAI->MarkHealAhead();
    return true;
}

void NoteAheadCast(Prediction& prediction, Player* healer, HealAhead const& plan)
{
    Spell* spell = Preparing(healer);
    if (!spell)
        return;

    HealAhead cast = plan;
    cast.leftMs = CastLeftMs(spell);
    cast.cast = spell;
    prediction.aheads.erase(healer->GetGUID());
    prediction.aheadCasts.insert_or_assign(healer->GetGUID(), cast);
}

SpikeAnswer const* DueSpike(Prediction const& prediction, Player* healer)
{
    auto const itr = prediction.spikes.find(healer->GetGUID());
    return itr != prediction.spikes.end() ? &itr->second : nullptr;
}

bool CastSpike(PlayerbotAI* botAI, SpikeAnswer const& answer, Player* tank, bool instantsOnly,
               std::function<bool(uint32)> const& spellHeld)
{
    auto const skipped = [botAI, &spellHeld](std::string const& heal)
    { return spellHeld && spellHeld(botAI->GetAiObjectContext()->GetValue<uint32>("spell id", heal)->Get()); };
    bool const cast = botAI->CanCastSpell(answer.spell, tank) && botAI->CastSpell(answer.spell, tank);
    if (!cast && (instantsOnly || !CastRaidThroughputHeal(botAI, tank, skipped)))
        return false;

    botAI->MarkHealAhead();
    return true;
}

void NoteSpikeCast(Prediction& prediction, Player* healer)
{
    prediction.spikes.erase(healer->GetGUID());
    prediction.aheadCasts.erase(healer->GetGUID());
}
}
