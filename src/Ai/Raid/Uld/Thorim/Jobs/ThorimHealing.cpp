/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimHealing.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "RaidCombatHelpers.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThorimCamp.h"
#include "ThorimFrostNova.h"
#include "ThorimLateHolds.h"
#include "ThorimLightning.h"
#include "ThorimOpening.h"
#include "ThorimRing.h"
#include "ThorimState.h"
#include "Timer.h"
#include <algorithm>
#include <limits>
#include <string>

namespace UldThorim
{
namespace
{
constexpr uint32 SPELL_INNERVATE = 29166;
constexpr uint32 PERIOD_MS = ULDUAR_THORIM_UNBALANCING_STRIKE_PERIOD_MS;

struct StrikeHeal
{
    Player* holder = nullptr;
    uint32 untilMs = 0;
};

StrikeHeal StrikeHealOf(Player* bot)
{
    if (!PartOf(bot).heals)
        return {};

    ThorimEncounterState const* state = bot->IsAlive() ? ThorimStateOf(bot) : nullptr;
    std::optional<uint32> const elapsedMs = state ? ThorimPhase2ElapsedMs(bot) : std::nullopt;
    std::optional<int32> const aheadMs = elapsedMs ? ThorimNextStrikeAheadMs(*state) : std::nullopt;
    StrikeHeal heal;
    heal.untilMs = static_cast<uint32>(std::max(0, aheadMs.value_or(0)));
    if (aheadMs && *aheadMs <= static_cast<int32>(ULDUAR_THORIM_STRIKE_HEAL_LEAD_MS) &&
        *elapsedMs + heal.untilMs >= ULDUAR_THORIM_STRIKE_HEAL_FROM_MS &&
        bot->GetHealthPct() > static_cast<float>(sPlayerbotAIConfig.CriticalHealth))
    {
        Player* tank = HeldBy(GetThorim(bot));
        if (tank && tank != bot && tank->IsAlive() && PlayerbotAI::IsTank(tank) &&
            tank->GetHealthPct() < ULDUAR_THORIM_STRIKE_HEAL_TOP_PCT &&
            bot->GetExactDist(tank) <= sPlayerbotAIConfig.HealDistance && bot->IsWithinLOSInMap(tank))
            heal.holder = tank;
    }

    return heal;
}

char const* MagicDispel(Player* bot)
{
    switch (bot->getClass())
    {
        case CLASS_PRIEST:
            return "dispel magic";
        case CLASS_PALADIN:
            return "cleanse";
        default:
            return nullptr;
    }
}

bool SparesInnervate(Player* bot) { return bot->getClass() == CLASS_DRUID && PlayerbotAI::IsRangedDps(bot); }

bool TakesInnervate(Player* member)
{
    return PlayerbotAI::IsHeal(member) && member->GetMaxPower(POWER_MANA) &&
           (!member->HasSpell(SPELL_INNERVATE) || member->GetSpellHistory()->HasCooldown(SPELL_INNERVATE));
}

bool SifSlowed(Player* member)
{
    return member->HasAura(SPELL_SIF_FROSTBOLT_VOLLEY_10) || member->HasAura(SPELL_SIF_FROSTBOLT_VOLLEY_25) ||
           member->HasAura(SPELL_SIF_FROSTBOLT_10) || member->HasAura(SPELL_SIF_FROSTBOLT_25);
}

bool SlowDispelDue(ThorimEncounterState const& state, Unit* boss, Unit* orb, Player* member)
{
    if (!TakesRangedSpot(member) || member->HasUnitState(UNIT_STATE_ROOT) || !SifSlowed(member) ||
        !InCampCone(boss, orb, *member))
        return false;

    ThorimMine const* mine = Known(state.mine, member->GetGUID());
    return !mine || mine->slowDispelLitMs != state.lightningOrbLitMs;
}
}

std::optional<int32> ThorimNextStrikeAheadMs(ThorimEncounterState const& state)
{
    if (!state.unbalancingStrikeMs)
        return std::nullopt;

    uint32 const now = getMSTime();
    uint32 const since = getMSTimeDiff(state.unbalancingStrikeMs, now);
    uint32 const late = since > ULDUAR_THORIM_STRIKE_HEAL_SLACK_MS ? since - ULDUAR_THORIM_STRIKE_HEAL_SLACK_MS : 0;
    uint32 const periods = std::max<uint32>(1, (late + PERIOD_MS - 1) / PERIOD_MS);
    return static_cast<int32>(state.unbalancingStrikeMs + periods * PERIOD_MS - now);
}

bool ThorimStrikeMissedSince(ThorimEncounterState const& state, uint32 sinceMs)
{
    uint32 const since = state.unbalancingStrikeMs ? GetMSTimeDiffToNow(state.unbalancingStrikeMs) : 0;
    uint32 const periods =
        since > ULDUAR_THORIM_STRIKE_HEAL_SLACK_MS ? (since - ULDUAR_THORIM_STRIKE_HEAL_SLACK_MS) / PERIOD_MS : 0;
    return periods && static_cast<int32>(state.unbalancingStrikeMs + periods * PERIOD_MS - sinceMs) > 0;
}

bool ThorimHealHeldForChain(Player* bot)
{
    return ThorimCampWaitingOnChain(bot) || ThorimRingWaitingOnChain(bot) || ThorimFrostNovaCastHeld(bot);
}

void ThorimTickUnbalancingStrike(ThorimEncounterState& state, Player* bot)
{
    if (!ThorimPhase2Active(bot))
    {
        state.unbalancingStrikeMs = 0;
        state.strikeScanMs = 0;
        return;
    }

    if (!ScanDue(state.strikeScanMs, ULDUAR_THORIM_STRIKE_SCAN_INTERVAL_MS))
        return;

    for (Player* member : LivingMembers(bot))
    {
        Aura const* strike = member->GetAura(SPELL_UNBALANCING_STRIKE);
        if (!strike || strike->GetMaxDuration() <= 0)
            continue;

        int32 const sinceMs = std::max(0, strike->GetMaxDuration() - strike->GetDuration());
        uint32 const struckMs = state.strikeScanMs - static_cast<uint32>(sinceMs);
        if (!state.unbalancingStrikeMs ||
            static_cast<int32>(struckMs - state.unbalancingStrikeMs) > static_cast<int32>(ULDUAR_THORIM_STRIKE_NEW_MS))
            state.unbalancingStrikeMs = struckMs;
    }
}

bool ThorimStrikeHealDue(Player* bot) { return StrikeHealOf(bot).holder; }

bool CastThorimStrikeHeal(Player* bot)
{
    auto const [holder, untilMs] = StrikeHealOf(bot);
    if (!holder)
        return false;

    PlayerbotAI* botAI = AiOf(bot);
    if (!botAI->HasAura("power word: shield", holder) && !botAI->HasAura("weakened soul", holder) &&
        botAI->CanCastSpell("power word: shield", holder) &&
        !ThorimOverdrawsExternal(bot, SpellIdOf(bot, "power word: shield")))
        return botAI->CastSpell("power word: shield", holder);

    bool const held = ThorimHealHeldForChain(bot);
    for (uint32 const lateMs : {untilMs, std::numeric_limits<uint32>::max()})
    {
        auto const skipped = [bot, held, lateMs](std::string const& heal)
        {
            uint32 const spellId = SpellIdOf(bot, heal);
            SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
            if (!info)
                return false;

            uint32 const castMs = info->IsChanneled() ? 0 : info->CalcCastTime(bot);
            return ThorimOverdrawsExternal(bot, spellId) || (held && (castMs > 0 || info->IsChanneled())) ||
                   castMs > lateMs;
        };
        if (CastRaidThroughputHeal(botAI, holder, skipped))
            return true;
    }

    return false;
}

Player* ThorimSlowDispelTarget(Player* bot)
{
    char const* spell = bot->IsAlive() && PartOf(bot).heals ? MagicDispel(bot) : nullptr;
    ThorimEncounterState const* state = spell ? ThorimStateOf(bot) : nullptr;
    Unit* orb = state && state->lightningOrbLitMs &&
                        GetMSTimeDiffToNow(state->lightningOrbLitMs) < ULDUAR_THORIM_LIGHTNING_CHARGE_WARNING_MS &&
                        ThorimPhase2Active(bot)
                    ? ThorimLitOrb(bot)
                    : nullptr;
    SpellInfo const* info = orb ? sSpellMgr->GetSpellInfo(SpellIdOf(bot, spell)) : nullptr;
    if (!info)
        return nullptr;

    float const range = info->GetMaxRange(true, bot);
    Player* walker = nullptr;
    for (Player* member : FloorMembers(bot))
        if (SlowDispelDue(*state, GetThorim(bot), orb, member) &&
            (member == bot || (bot->IsWithinCombatRange(member, range) && bot->IsWithinLOSInMap(member))) &&
            (!walker || bot->GetExactDist(member) < bot->GetExactDist(walker)))
            walker = member;

    return walker && AiOf(bot)->CanCastSpell(spell, walker) ? walker : nullptr;
}

bool CastThorimSlowDispel(Player* bot)
{
    Player* walker = ThorimSlowDispelTarget(bot);
    if (!walker || !AiOf(bot)->CastSpell(MagicDispel(bot), walker))
        return false;

    Mine(walker).slowDispelLitMs = WriteThorimState(bot).lightningOrbLitMs;
    return true;
}

bool ThorimInnervateSaved(Player* bot)
{
    if (!SparesInnervate(bot) || !ThorimPhase2Active(bot))
        return false;

    for (Player* member : LivingMembers(bot))
        if (TakesInnervate(member))
            return true;

    return false;
}

Player* ThorimInnervateTarget(Player* bot)
{
    SpellInfo const* info = bot->IsAlive() && SparesInnervate(bot) && bot->HasSpell(SPELL_INNERVATE) &&
                                    !bot->GetSpellHistory()->HasCooldown(SPELL_INNERVATE) && ThorimPhase2Active(bot)
                                ? sSpellMgr->GetSpellInfo(SPELL_INNERVATE)
                                : nullptr;
    if (!info)
        return nullptr;

    float const range = info->GetMaxRange(true, bot);
    Player* driest = nullptr;
    for (Player* member : LivingMembers(bot))
        if (TakesInnervate(member) && !member->HasAura(SPELL_INNERVATE) &&
            member->GetPowerPct(POWER_MANA) <
                (driest ? driest->GetPowerPct(POWER_MANA) : ULDUAR_THORIM_INNERVATE_MANA_PCT) &&
            bot->IsWithinCombatRange(member, range) && bot->IsWithinLOSInMap(member))
            driest = member;

    return driest && AiOf(bot)->CanCastSpell(SPELL_INNERVATE, driest) ? driest : nullptr;
}

bool CastThorimInnervate(Player* bot)
{
    Player* healer = ThorimInnervateTarget(bot);
    return healer && AiOf(bot)->CastSpell(SPELL_INNERVATE, healer);
}
}
