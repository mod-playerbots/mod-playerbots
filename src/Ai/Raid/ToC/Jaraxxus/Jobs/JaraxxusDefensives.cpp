/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JaraxxusDefensives.h"

#include <algorithm>

#include "ObjectAccessor.h"
#include "Player.h"
#include "Playerbots.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "JaraxxusFlames.h"
#include "JaraxxusHealing.h"
#include "JaraxxusNetherPower.h"
#include "JaraxxusState.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCJaraxxus
{
namespace
{
constexpr float JARAXXUS_NETHER_POWER_PER_STACK = 0.2f;

enum class InfernoPhase : uint8
{
    None,
    Coming,
    Running
};

struct InfernoMemo
{
    bool valid = false;
    uint32 instanceId = 0;
    uint32 ms = 0;
    InfernoPhase phase = InfernoPhase::None;
    RaidPredictedHit hit;
};

uint32 PeriodicDamageLeft(Aura const* aura)
{
    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
    {
        AuraEffect const* effect = aura->GetEffect(i);
        if (!effect || effect->GetAuraType() != SPELL_AURA_PERIODIC_DAMAGE)
            continue;

        int32 const ticks = std::max(effect->GetTotalTicks() - static_cast<int32>(effect->GetTickNumber()), 0);
        return static_cast<uint32>(std::max(effect->GetAmount(), 0) * ticks);
    }

    return 0;
}

uint32 PeriodicTickOf(uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info)
        return 0;

    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
    {
        SpellEffectInfo const& effect = info->Effects[i];
        if (effect.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE)
            return static_cast<uint32>(std::max(effect.BasePoints + (effect.DieSides + 1) / 2, 0));
    }

    return 0;
}

bool CannotChannel(Player* player)
{
    return HasMistressKiss(player) || GetJaraxxusFlameRole(player) != JaraxxusFlameRole::None;
}

InfernoPhase InfernoFor(Player* bot, RaidPredictedHit& hit)
{
    thread_local InfernoMemo memo;
    uint32 const now = getMSTime();
    if (memo.valid && memo.instanceId == bot->GetInstanceId() && memo.ms == now)
    {
        hit = memo.hit;
        return memo.phase;
    }

    memo.valid = true;
    memo.instanceId = bot->GetInstanceId();
    memo.ms = now;
    memo.phase = InfernoPhase::None;
    memo.hit = RaidPredictedHit();

    RaidPredictedHit next;
    next.durationMs = (JARAXXUS_INFERNO_TICKS - 1) * IN_MILLISECONDS;
    next.school = SPELL_SCHOOL_MASK_FIRE;
    next.noChannel = &CannotChannel;

    uint32 const infernoId = sSpellMgr->GetSpellIdForDifficulty(SPELL_BURNING_INFERNO, bot);
    for (Player* member : AliveMembersOnMap(bot))
    {
        Aura const* running = member->GetAura(infernoId);
        if (!running)
            continue;

        uint32 const elapsed = static_cast<uint32>(std::max(running->GetMaxDuration() - running->GetDuration(), 0));
        next.startMs = now - elapsed + JARAXXUS_INFERNO_FIRST_TICK_MS;
        next.damage = PeriodicDamageLeft(running);
        memo.phase = InfernoPhase::Running;
        memo.hit = next;
        hit = next;
        return memo.phase;
    }

    Unit* target = IncinerateFleshTargetFor(bot);
    Aura const* incinerate =
        target ? target->GetAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_INCINERATE_FLESH, target)) : nullptr;
    if (!incinerate || incinerate->GetDuration() > static_cast<int32>(JARAXXUS_INFERNO_LEAD_MS) ||
        !IncinerateAbsorbLeft(target))
        return memo.phase;

    float const power =
        1.0f + JARAXXUS_NETHER_POWER_PER_STACK * static_cast<float>(JaraxxusNetherPowerStacks(GET_PLAYERBOT_AI(bot)));
    next.startMs = now + static_cast<uint32>(std::max(incinerate->GetDuration(), 0)) + JARAXXUS_INFERNO_FIRST_TICK_MS;
    next.damage = static_cast<uint32>(PeriodicTickOf(infernoId) * JARAXXUS_INFERNO_TICKS * power);
    memo.phase = InfernoPhase::Coming;
    memo.hit = next;
    hit = next;
    return memo.phase;
}
}

std::vector<Player*> GetJaraxxusPinnedCasters(Player* bot)
{
    std::vector<Player*> pinned;
    if (!StateOf(bot))
        return pinned;

    thread_local ToCGroupMemo<std::vector<ObjectGuid>> pinnedCasters;
    std::vector<ObjectGuid> const& casters = pinnedCasters.Get(bot, [bot](std::vector<ObjectGuid>& out)
    {
        for (Player* member : AliveMembersOnMap(bot))
        {
            if (!member->HasUnitState(UNIT_STATE_CASTING) || !GET_PLAYERBOT_AI(member))
                continue;

            if (HasMistressKiss(member) || IsLegionFlameCarrier(member) || JaraxxusRaidCoverPinned(member))
                out.push_back(member->GetGUID());
        }
    });

    for (ObjectGuid const& guid : casters)
        if (Player* caster = ObjectAccessor::GetPlayer(*bot, guid))
            pinned.push_back(caster);

    return pinned;
}

bool GetJaraxxusBurningInferno(PlayerbotAI* botAI, RaidPredictedHit& hit)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    return StateOf(bot) && InfernoFor(bot, hit) != InfernoPhase::None;
}

bool GetJaraxxusPersonalHit(PlayerbotAI* botAI, RaidPredictedHit& hit)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!StateOf(bot) || !bot->IsAlive())
        return false;

    uint32 const now = getMSTime();
    if (Aura const* own = bot->GetAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_BURNING_INFERNO, bot)))
    {
        InfernoFor(bot, hit);
        uint32 const elapsed = static_cast<uint32>(std::max(own->GetMaxDuration() - own->GetDuration(), 0));
        hit.startMs = now - elapsed + JARAXXUS_INFERNO_FIRST_TICK_MS;
        hit.damage = PeriodicDamageLeft(own);
        return true;
    }

    if (InfernoFor(bot, hit) == InfernoPhase::Coming)
        return true;

    if (!IsLegionFlameCarrier(bot) || bot->GetHealthPct() >= JARAXXUS_CARRIER_DEFENSIVE_PCT)
        return false;

    uint32 const trailId = sSpellMgr->GetSpellIdForDifficulty(SPELL_LEGION_FLAME_TRAIL, bot);
    hit = RaidPredictedHit();
    hit.school = SPELL_SCHOOL_MASK_FIRE;
    if (Aura const* trail = bot->GetAura(trailId))
    {
        hit.startMs = now;
        hit.durationMs = static_cast<uint32>(std::max(trail->GetDuration(), 0));
        hit.damage = PeriodicDamageLeft(trail);
        return true;
    }

    Aura const* warning = bot->GetAura(sSpellMgr->GetSpellIdForDifficulty(SPELL_LEGION_FLAME, bot));
    if (!warning)
        return false;

    SpellInfo const* info = sSpellMgr->GetSpellInfo(trailId);
    uint32 const ticks = info ? static_cast<uint32>(std::max(info->GetMaxDuration(), 0)) / IN_MILLISECONDS : 0;
    hit.startMs = now + static_cast<uint32>(std::max(warning->GetDuration(), 0)) + IN_MILLISECONDS;
    hit.durationMs = ticks > 1 ? (ticks - 1) * IN_MILLISECONDS : 0;
    hit.damage = PeriodicTickOf(trailId) * ticks;
    return true;
}

bool JaraxxusRaidCoverHeld(PlayerbotAI* botAI)
{
    RaidPredictedHit hit;
    return GetJaraxxusBurningInferno(botAI, hit) && RaidHitLeadIn(hit);
}

bool JaraxxusMagicHitOnBot(PlayerbotAI* botAI)
{
    RaidPredictedHit hit;
    return botAI && (IsLegionFlameCarrier(botAI->GetBot()) || GetJaraxxusBurningInferno(botAI, hit));
}

bool JaraxxusRaidCoverPinned(Player* member)
{
    PlayerbotAI* memberAI = GET_PLAYERBOT_AI(member);
    RaidPredictedHit hit;
    return memberAI && GetJaraxxusBurningInferno(memberAI, hit) &&
           GetRaidCover(memberAI, TOC_DEFENSIVE_SCOPE, &hit) != RaidCover::None;
}
}
