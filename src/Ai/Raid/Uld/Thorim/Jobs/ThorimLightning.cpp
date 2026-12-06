/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimLightning.h"

#include <algorithm>
#include <list>

#include "Creature.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "ThorimBlizzard.h"
#include "Timer.h"

namespace UldThorim
{
namespace
{
bool ThorimChainLightningCasting(Unit* boss, int32& remainingMs, int32& castMs)
{
    Spell* spell = boss ? boss->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    if (!spell || !spell->GetSpellInfo())
        return false;

    uint32 const id = spell->GetSpellInfo()->Id;
    if (id != SPELL_THORIM_CHAIN_LIGHTNING_10 && id != SPELL_THORIM_CHAIN_LIGHTNING_25)
        return false;

    remainingMs = std::max(0, spell->GetCastTimeRemaining());
    castMs = std::max(remainingMs, spell->GetCastTime());
    return true;
}

bool ThorimChainLightningCasting(Unit* boss)
{
    int32 remainingMs = 0;
    int32 castMs = 0;
    return ThorimChainLightningCasting(boss, remainingMs, castMs);
}

bool ThorimChainLightningLanded(ThorimEncounterState const& state)
{
    if (!state.chainLightningEndMs || !state.lightningOrbLitMs)
        return false;

    return GetMSTimeDiffToNow(state.chainLightningEndMs) <=
           GetMSTimeDiffToNow(state.lightningOrbLitMs) + ULDUAR_THORIM_CHAIN_WAIT_LEAD_MS;
}

uint32 ThorimChainWaitEndMs(ThorimEncounterState const& state)
{
    uint32 const litMs = state.lightningOrbLitMs;
    uint32 const capMs = litMs + ULDUAR_THORIM_CHAIN_WAIT_CAP_MS;
    if (!state.chainLightningStartMs)
        return capMs;

    int32 const sinceCast = static_cast<int32>(litMs - state.chainLightningStartMs) -
                            static_cast<int32>(ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS);
    if (sinceCast <= 0)
        return capMs;

    uint32 const periods = std::max<uint32>(
        1, (static_cast<uint32>(sinceCast) + ULDUAR_THORIM_CHAIN_LIGHTNING_PERIOD_MS - 1) /
               ULDUAR_THORIM_CHAIN_LIGHTNING_PERIOD_MS);
    uint32 const predictedMs = state.chainLightningStartMs + periods * ULDUAR_THORIM_CHAIN_LIGHTNING_PERIOD_MS;
    int32 const afterLit = static_cast<int32>(predictedMs - litMs);
    if (afterLit > static_cast<int32>(ULDUAR_THORIM_CHAIN_WAIT_MAX_MS))
        return capMs;

    int32 const pastCap = std::min(afterLit + static_cast<int32>(ULDUAR_THORIM_CHAIN_WAIT_SLACK_MS),
                                   static_cast<int32>(ULDUAR_THORIM_CHAIN_WAIT_MAX_MS)) -
                          static_cast<int32>(ULDUAR_THORIM_CHAIN_WAIT_CAP_MS);
    return pastCap > 0 ? capMs + static_cast<uint32>(pastCap) : capMs;
}
}

float ThorimConeReach(Player* bot, uint32 setOffMs)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->lightningOrbLitMs)
        return 0.0f;

    uint32 const warningMs = ULDUAR_THORIM_LIGHTNING_CHARGE_WARNING_MS - ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS;
    uint32 const elapsedMs = getMSTimeDiff(state->lightningOrbLitMs, setOffMs);
    if (elapsedMs >= warningMs)
        return 0.0f;

    return bot->GetSpeed(MOVE_RUN) * static_cast<float>(warningMs - elapsedMs) / 1000.0f;
}

bool ThorimWalkBeatsCone(Player* bot, Position const& spot, uint32 setOffMs)
{
    float reach = ThorimConeReach(bot, setOffMs);
    if (!bot->HasAura(SPELL_SIF_BLIZZARD_ZONE_10) && !bot->HasAura(SPELL_SIF_BLIZZARD_ZONE_25) &&
        ThorimWalkUnderBlizzard(bot, *bot, spot))
        reach *= ULDUAR_THORIM_BLIZZARD_SPEED_FACTOR;

    return bot->GetExactDist2d(&spot) <= reach;
}

bool ThorimNoteChainLightning(ThorimEncounterState& state, Unit* boss)
{
    int32 remainingMs = 0;
    int32 castMs = 0;
    if (!ThorimChainLightningCasting(boss, remainingMs, castMs))
        return false;

    state.chainLightningEndMs = getMSTime() + static_cast<uint32>(remainingMs);
    state.chainLightningStartMs = state.chainLightningEndMs - static_cast<uint32>(castMs);
    return true;
}

bool ThorimChainWaitDue(ThorimEncounterState const& state, Unit* boss)
{
    if (ThorimChainLightningCasting(boss))
        return true;

    return state.lightningOrbLitMs && !ThorimChainLightningLanded(state) &&
           static_cast<int32>(ThorimChainWaitEndMs(state) - getMSTime()) > 0;
}

uint32 ThorimChainWaitSetOff(ThorimEncounterState const& state, Unit* boss)
{
    return ThorimChainLightningCasting(boss) ? state.chainLightningEndMs : ThorimChainWaitEndMs(state);
}

bool ThorimChainLightningLandsWithin(ThorimEncounterState const& state, Unit* boss, uint32 withinMs)
{
    if (ThorimChainLightningCasting(boss))
        return true;

    if (!state.chainLightningStartMs)
        return false;

    uint32 const now = getMSTime();
    int32 const since = static_cast<int32>(now - state.chainLightningStartMs) -
                        static_cast<int32>(ULDUAR_THORIM_CHAIN_WAIT_SLACK_MS);
    uint32 const periods =
        since <= 0 ? 1
                   : std::max<uint32>(1, (static_cast<uint32>(since) + ULDUAR_THORIM_CHAIN_LIGHTNING_PERIOD_MS - 1) /
                                             ULDUAR_THORIM_CHAIN_LIGHTNING_PERIOD_MS);
    uint32 const castMs = state.chainLightningEndMs - state.chainLightningStartMs;
    uint32 const landMs = state.chainLightningStartMs + periods * ULDUAR_THORIM_CHAIN_LIGHTNING_PERIOD_MS + castMs;
    return static_cast<int32>(landMs - now) <= static_cast<int32>(withinMs);
}

bool GetThorimLightningChargeHit(PlayerbotAI* botAI, RaidPredictedHit& hit)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || !bot->IsAlive() || PlayerbotAI::IsTank(bot))
        return false;

    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->lightningOrbLitMs)
        return false;

    uint32 const startMs = state->lightningOrbLitMs + ULDUAR_THORIM_LIGHTNING_CHARGE_WARNING_MS -
                           ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS;

    // A start already past wraps getMSTimeDiff to a huge value, so a stale latch fails closed here.
    if (getMSTimeDiff(getMSTime(), startMs) > RAID_PERSONAL_LEAD_MS)
        return false;

    if (!ThorimPhase2Active(botAI))
        return false;

    Unit* boss = GetThorim(botAI);
    Unit* orb = ThorimChargedThunderOrb(botAI, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
    if (!boss || !orb)
        return false;

    float const coneBearing = BearingFromBoss(boss, orb->GetPositionX(), orb->GetPositionY());
    if (!InLightningChargeConeRanged(BearingFromBoss(boss, bot->GetPositionX(), bot->GetPositionY()),
                                     coneBearing))
        return false;

    hit.startMs = startMs;
    hit.damage = ULDUAR_THORIM_LIGHTNING_CHARGE_DAMAGE;
    hit.school = SPELL_SCHOOL_MASK_NATURE;
    return true;
}

Unit* ThorimChargedThunderOrb(PlayerbotAI* botAI, uint32 markerSpell)
{
    ThorimEncounterState const* state = ThorimStateOf(botAI ? botAI->GetBot() : nullptr);
    if (!state)
        return nullptr;

    bool const lightning = markerSpell == SPELL_THORIM_LIGHTNING_ORB_VISUAL;
    Unit* cached = botAI->GetUnit(lightning ? state->lightningOrbGuid : state->chargedOrbGuid);
    return cached && cached->HasAura(markerSpell) ? cached : nullptr;
}

void ScanThorimOrb(ThorimEncounterState& state, Player* bot, uint32 markerSpell)
{
    bool const lightning = markerSpell == SPELL_THORIM_LIGHTNING_ORB_VISUAL;
    ObjectGuid& cachedGuid = lightning ? state.lightningOrbGuid : state.chargedOrbGuid;
    uint32& scanMs = lightning ? state.lightningOrbScanMs : state.orbScanMs;

    if (scanMs && GetMSTimeDiffToNow(scanMs) < ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS)
        return;

    scanMs = getMSTime();

    Unit* found = nullptr;
    std::list<Creature*> orbs;
    bot->GetCreatureListWithEntryInGrid(orbs, NPC_THORIM_THUNDER_ORB, ULDUAR_THORIM_LIGHTNING_CHARGE_RANGE);
    for (Creature* orb : orbs)
    {
        if (orb && orb->HasAura(markerSpell))
        {
            found = orb;
            break;
        }
    }

    if (lightning)
    {
        if (found && cachedGuid.IsEmpty())
        {
            state.lightningOrbLitMs = getMSTime();
            state.lightningOrbLastLitMs = state.lightningOrbLitMs;
        }
        else if (!found)
            state.lightningOrbLitMs = 0;
    }

    cachedGuid = found ? found->GetGUID() : ObjectGuid::Empty;
}
}
