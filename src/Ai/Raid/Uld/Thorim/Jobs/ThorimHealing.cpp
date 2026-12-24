/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimHealing.h"

#include <algorithm>
#include <limits>
#include <string>

#include "AiObjectContext.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidCombatHelpers.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThorimCamp.h"
#include "ThorimLateHolds.h"
#include "ThorimLightning.h"
#include "ThorimOpening.h"
#include "ThorimRing.h"
#include "ThorimState.h"
#include "Timer.h"

namespace UldThorim
{
bool ThorimNextStrikeAheadMs(ThorimEncounterState const& state, int32& aheadMs)
{
    if (!state.unbalancingStrikeMs)
        return false;

    uint32 const now = getMSTime();
    uint32 const since = getMSTimeDiff(state.unbalancingStrikeMs, now);
    uint32 const late = since > ULDUAR_THORIM_STRIKE_HEAL_SLACK_MS ? since - ULDUAR_THORIM_STRIKE_HEAL_SLACK_MS : 0;
    uint32 const period = ULDUAR_THORIM_UNBALANCING_STRIKE_PERIOD_MS;
    uint32 const periods = std::max<uint32>(1, (late + period - 1) / period);
    aheadMs = static_cast<int32>(state.unbalancingStrikeMs + periods * period - now);
    return true;
}

bool ThorimStrikeMissedSince(ThorimEncounterState const& state, uint32 sinceMs)
{
    if (!state.unbalancingStrikeMs)
        return false;

    uint32 const since = getMSTimeDiff(state.unbalancingStrikeMs, getMSTime());
    uint32 const period = ULDUAR_THORIM_UNBALANCING_STRIKE_PERIOD_MS;
    uint32 const periods = since > ULDUAR_THORIM_STRIKE_HEAL_SLACK_MS
                               ? (since - ULDUAR_THORIM_STRIKE_HEAL_SLACK_MS) / period
                               : 0;
    return periods && static_cast<int32>(state.unbalancingStrikeMs + periods * period - sinceMs) > 0;
}

namespace
{
constexpr uint32 SPELL_INNERVATE = 29166;

bool ThorimStrikeDueWithin(ThorimEncounterState const& state, uint32& untilMs)
{
    int32 ahead = 0;
    if (!ThorimNextStrikeAheadMs(state, ahead) || ahead > static_cast<int32>(ULDUAR_THORIM_STRIKE_HEAL_LEAD_MS))
        return false;

    untilMs = ahead > 0 ? static_cast<uint32>(ahead) : 0;
    return true;
}

bool ThorimHealHeldForChain(PlayerbotAI* botAI, Player* bot)
{
    return ThorimCampWaitingOnChain(botAI, bot) || ThorimRingWaitingOnChain(botAI, bot);
}

char const* ThorimMagicDispel(Player* bot)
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

bool TakesInnervate(Player* member, uint32 instanceId)
{
    return MemberCounts(member, instanceId) && PlayerbotAI::IsHeal(member) && member->GetMaxPower(POWER_MANA) &&
           (!member->HasSpell(SPELL_INNERVATE) || member->GetSpellHistory()->HasCooldown(SPELL_INNERVATE));
}

bool ThorimSifSlowed(Player* member)
{
    for (uint32 spell : {SPELL_SIF_FROSTBOLT_VOLLEY_10, SPELL_SIF_FROSTBOLT_VOLLEY_25, SPELL_SIF_FROSTBOLT_10,
                         SPELL_SIF_FROSTBOLT_25})
        if (member->HasAura(spell))
            return true;

    return false;
}

bool ThorimSlowDispelDue(ThorimEncounterState const& state, Unit* boss, Unit* orb, Player* member)
{
    if (!member->IsInWorld() || member->GetPositionZ() > ULDUAR_THORIM_AXIS_Z_FLOOR_THRESHOLD ||
        !TakesRangedSpot(member) || member->HasUnitState(UNIT_STATE_ROOT) || !ThorimSifSlowed(member) ||
        !InLightningChargeConeRanged(BearingFromBoss(boss, member->GetPositionX(), member->GetPositionY()),
                                     BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY())))
        return false;

    auto const mine = state.mine.find(member->GetGUID());
    return mine == state.mine.end() || mine->second.slowDispelLitMs != state.lightningOrbLitMs;
}
}

void ThorimTickUnbalancingStrike(ThorimEncounterState& state, PlayerbotAI* botAI)
{
    if (!ThorimPhase2Active(botAI))
    {
        state.unbalancingStrikeMs = 0;
        state.strikeScanMs = 0;
        return;
    }

    uint32 const now = getMSTime();
    if (state.strikeScanMs && getMSTimeDiff(state.strikeScanMs, now) < ULDUAR_THORIM_STRIKE_SCAN_INTERVAL_MS)
        return;

    state.strikeScanMs = now;

    Player* bot = botAI->GetBot();
    Group* group = bot->GetGroup();
    if (!group)
        return;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!MemberCounts(member, bot->GetInstanceId()))
            continue;

        Aura const* strike = member->GetAura(SPELL_UNBALANCING_STRIKE);
        if (!strike || strike->GetMaxDuration() <= 0)
            continue;

        int32 const sinceMs = std::max(0, strike->GetMaxDuration() - strike->GetDuration());
        uint32 const struckMs = now - static_cast<uint32>(sinceMs);
        if (!state.unbalancingStrikeMs ||
            static_cast<int32>(struckMs - state.unbalancingStrikeMs) > static_cast<int32>(ULDUAR_THORIM_STRIKE_NEW_MS))
            state.unbalancingStrikeMs = struckMs;
    }
}

Player* ThorimStrikeHealTarget(PlayerbotAI* botAI, Player* bot, uint32& untilMs)
{
    if (!bot || !PlayerbotAI::IsHeal(bot))
        return nullptr;

    Player* holder = nullptr;
    ThorimEncounterState const* state = ThorimStateOf(bot);
    Unit* boss = GetThorim(botAI);
    uint32 elapsedMs = 0;
    if (state && boss && bot->IsAlive() && ThorimPhase2ElapsedMs(botAI, elapsedMs) &&
        ThorimStrikeDueWithin(*state, untilMs) && elapsedMs + untilMs >= ULDUAR_THORIM_STRIKE_HEAL_FROM_MS &&
        bot->GetHealthPct() > static_cast<float>(sPlayerbotAIConfig.CriticalHealth))
    {
        Unit* victim = boss->GetVictim();
        Player* tank = victim ? victim->ToPlayer() : nullptr;
        if (tank && tank != bot && tank->IsAlive() && PlayerbotAI::IsTank(tank) &&
            tank->GetHealthPct() < ULDUAR_THORIM_STRIKE_HEAL_TOP_PCT &&
            bot->GetExactDist(tank) <= sPlayerbotAIConfig.HealDistance && bot->IsWithinLOSInMap(tank))
            holder = tank;
    }

    return holder;
}

bool CastThorimStrikeHeal(PlayerbotAI* botAI, Player* holder, uint32 untilMs)
{
    Player* bot = botAI->GetBot();
    auto const spellIdOf = [botAI](std::string const& name)
    { return botAI->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get(); };
    if (!botAI->HasAura("power word: shield", holder) && !botAI->HasAura("weakened soul", holder) &&
        botAI->CanCastSpell("power word: shield", holder) &&
        !ThorimOverdrawsExternal(botAI, spellIdOf("power word: shield")))
        return botAI->CastSpell("power word: shield", holder);

    bool const held = ThorimHealHeldForChain(botAI, bot);
    auto const skipped = [botAI, bot, held, &spellIdOf](std::string const& heal, uint32 lateMs)
    {
        uint32 const spellId = spellIdOf(heal);
        SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        if (!info)
            return false;

        if (ThorimOverdrawsExternal(botAI, spellId))
            return true;

        uint32 const castMs = info->IsChanneled() ? 0 : info->CalcCastTime(bot);
        return (held && (castMs > 0 || info->IsChanneled())) || castMs > lateMs;
    };

    if (CastRaidThroughputHeal(botAI, holder,
                               [&skipped, untilMs](std::string const& heal) { return skipped(heal, untilMs); }))
        return true;

    return CastRaidThroughputHeal(botAI, holder, [&skipped](std::string const& heal)
                                  { return skipped(heal, std::numeric_limits<uint32>::max()); });
}

Player* ThorimSlowDispelTarget(PlayerbotAI* botAI, Player* bot, char const*& spell)
{
    spell = bot && bot->IsAlive() && PlayerbotAI::IsHeal(bot) ? ThorimMagicDispel(bot) : nullptr;
    ThorimEncounterState const* state = spell ? ThorimStateOf(bot) : nullptr;
    Unit* boss = state && state->lightningOrbLitMs && ThorimPhase2Active(botAI) ? GetThorim(botAI) : nullptr;
    Unit* orb = boss ? ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL) : nullptr;
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!orb || !group ||
        GetMSTimeDiffToNow(state->lightningOrbLitMs) >= ULDUAR_THORIM_LIGHTNING_CHARGE_WARNING_MS)
        return nullptr;

    uint32 const spellId = botAI->GetAiObjectContext()->GetValue<uint32>("spell id", spell)->Get();
    SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
    if (!info)
        return nullptr;

    float const range = info->GetMaxRange(true, bot);
    Player* walker = nullptr;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!MemberCounts(member, bot->GetInstanceId()) || !ThorimSlowDispelDue(*state, boss, orb, member) ||
            (member != bot && (!bot->IsWithinCombatRange(member, range) || !bot->IsWithinLOSInMap(member))))
            continue;

        if (!walker || bot->GetExactDist(member) < bot->GetExactDist(walker))
            walker = member;
    }

    return walker && botAI->CanCastSpell(spell, walker) ? walker : nullptr;
}

bool CastThorimSlowDispel(PlayerbotAI* botAI, Player* walker, char const* spell)
{
    if (!botAI->CastSpell(spell, walker))
        return false;

    ThorimNoteSlowDispel(botAI->GetBot(), walker);
    return true;
}

bool ThorimInnervateSaved(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Group* group = SparesInnervate(bot) && ThorimPhase2Active(botAI) ? bot->GetGroup() : nullptr;
    if (!group)
        return false;

    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        if (TakesInnervate(ref->GetSource(), bot->GetInstanceId()))
            return true;

    return false;
}

Player* ThorimInnervateTarget(PlayerbotAI* botAI, Player* bot)
{
    Group* group = bot && bot->IsAlive() && SparesInnervate(bot) && bot->HasSpell(SPELL_INNERVATE) &&
                           !bot->GetSpellHistory()->HasCooldown(SPELL_INNERVATE) && ThorimPhase2Active(botAI)
                       ? bot->GetGroup()
                       : nullptr;
    SpellInfo const* info = group ? sSpellMgr->GetSpellInfo(SPELL_INNERVATE) : nullptr;
    if (!info)
        return nullptr;

    float const range = info->GetMaxRange(true, bot);
    Player* driest = nullptr;
    float lowest = ULDUAR_THORIM_INNERVATE_MANA_PCT;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        Player* member = ref->GetSource();
        if (!TakesInnervate(member, bot->GetInstanceId()) || member->HasAura(SPELL_INNERVATE) ||
            !bot->IsWithinCombatRange(member, range) || !bot->IsWithinLOSInMap(member))
            continue;

        float const mana = member->GetPowerPct(POWER_MANA);
        if (mana >= lowest)
            continue;

        driest = member;
        lowest = mana;
    }

    return driest && botAI->CanCastSpell(SPELL_INNERVATE, driest) ? driest : nullptr;
}

bool CastThorimInnervate(PlayerbotAI* botAI, Player* healer) { return botAI->CastSpell(SPELL_INNERVATE, healer); }
}
