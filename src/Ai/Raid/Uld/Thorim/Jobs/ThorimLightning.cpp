/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimLightning.h"
#include "Creature.h"
#include "PlayerbotAI.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "ThorimBlizzard.h"
#include "ThorimState.h"
#include "Timer.h"
#include <algorithm>
#include <list>

namespace UldThorim
{
namespace
{
constexpr int32 CHAIN_WAIT_CAP_MS = static_cast<int32>(ULDUAR_THORIM_CHAIN_WAIT_CAP_MS);
constexpr int32 CHAIN_WAIT_SLACK_MS = static_cast<int32>(ULDUAR_THORIM_CHAIN_WAIT_SLACK_MS);
constexpr int32 CHAIN_WAIT_MAX_MS = static_cast<int32>(ULDUAR_THORIM_CHAIN_WAIT_MAX_MS);

Unit* MarkedOrb(Player* bot, ObjectGuid guid, uint32 marker)
{
    Unit* orb = guid ? ObjectAccessor::GetUnit(*bot, guid) : nullptr;
    return orb && orb->HasAura(marker) ? orb : nullptr;
}

ObjectGuid FindMarkedOrb(Player* bot, uint32 marker)
{
    std::list<Creature*> orbs;
    bot->GetCreatureListWithEntryInGrid(orbs, NPC_THORIM_THUNDER_ORB, ULDUAR_THORIM_LIGHTNING_CHARGE_RANGE);
    for (Creature* orb : orbs)
        if (orb->HasAura(marker))
            return orb->GetGUID();

    return ObjectGuid::Empty;
}

Spell* ChainLightningCast(Unit* boss)
{
    Spell* spell = boss ? boss->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    uint32 const id = spell && spell->GetSpellInfo() ? spell->GetSpellInfo()->Id : 0;
    return id == SPELL_THORIM_CHAIN_LIGHTNING_10 || id == SPELL_THORIM_CHAIN_LIGHTNING_25 ? spell : nullptr;
}

bool ChainLightningLanded(ThorimEncounterState const& state)
{
    return state.chainLightningEndMs && state.lightningOrbLitMs &&
           GetMSTimeDiffToNow(state.chainLightningEndMs) <=
               GetMSTimeDiffToNow(state.lightningOrbLitMs) + ULDUAR_THORIM_CHAIN_WAIT_LEAD_MS;
}

uint32 NextChainLightningMs(ThorimEncounterState const& state, int32 sinceMs)
{
    uint32 const periods = sinceMs <= 0 ? 1
                                        : (static_cast<uint32>(sinceMs) + ULDUAR_THORIM_CHAIN_LIGHTNING_PERIOD_MS - 1) /
                                              ULDUAR_THORIM_CHAIN_LIGHTNING_PERIOD_MS;
    return state.chainLightningStartMs + periods * ULDUAR_THORIM_CHAIN_LIGHTNING_PERIOD_MS;
}

uint32 ChainWaitEndMs(ThorimEncounterState const& state)
{
    uint32 const litMs = state.lightningOrbLitMs;
    uint32 const capMs = litMs + ULDUAR_THORIM_CHAIN_WAIT_CAP_MS;
    int32 const sinceCast = static_cast<int32>(litMs - state.chainLightningStartMs) -
                            static_cast<int32>(ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS);
    if (!state.chainLightningStartMs || sinceCast <= 0)
        return capMs;

    int32 const afterLit = static_cast<int32>(NextChainLightningMs(state, sinceCast) - litMs);
    if (afterLit > CHAIN_WAIT_MAX_MS)
        return capMs;

    return capMs +
           std::max(std::min(afterLit + CHAIN_WAIT_SLACK_MS, CHAIN_WAIT_MAX_MS) - CHAIN_WAIT_CAP_MS, 0);
}

bool LightningChargeHit(Player* bot, RaidPredictedHit& hit)
{
    ThorimEncounterState const* state =
        bot->IsAlive() && !PartOf(bot).tank ? ThorimStateOf(bot) : nullptr;
    if (!state || !state->lightningOrbLitMs)
        return false;

    hit.startMs = state->lightningOrbLitMs + ULDUAR_THORIM_LIGHTNING_CHARGE_WARNING_MS -
                  ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS;
    hit.damage = ULDUAR_THORIM_LIGHTNING_CHARGE_DAMAGE;
    hit.school = SPELL_SCHOOL_MASK_NATURE;

    // A start already past wraps getMSTimeDiff to a huge value, so a stale latch fails closed here.
    if (getMSTimeDiff(getMSTime(), hit.startMs) > RAID_PERSONAL_LEAD_MS || !ThorimPhase2Active(bot))
        return false;

    Unit* orb = ThorimLitOrb(bot);
    return orb && InCampCone(GetThorim(bot), orb, *bot);
}
}

Unit* ThorimLitOrb(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state ? MarkedOrb(bot, state->lightningOrbGuid, SPELL_THORIM_LIGHTNING_ORB_VISUAL) : nullptr;
}

Unit* ThorimChargedOrb(Player* bot)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    return state ? MarkedOrb(bot, state->chargedOrbGuid, SPELL_THORIM_CHARGE_ORB) : nullptr;
}

void ScanThorimLitOrb(ThorimEncounterState& state, Player* bot)
{
    if (!ScanDue(state.lightningOrbScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        return;

    ObjectGuid const found = FindMarkedOrb(bot, SPELL_THORIM_LIGHTNING_ORB_VISUAL);
    if (!found)
        state.lightningOrbLitMs = 0;
    else if (state.lightningOrbGuid.IsEmpty())
        state.lightningOrbLitMs = state.lightningOrbLastLitMs = getMSTime();

    state.lightningOrbGuid = found;
}

void ScanThorimChargedOrb(ThorimEncounterState& state, Player* bot)
{
    if (ScanDue(state.orbScanMs, ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS))
        state.chargedOrbGuid = FindMarkedOrb(bot, SPELL_THORIM_CHARGE_ORB);
}

float ThorimConeReach(Player* bot, uint32 setOffMs)
{
    ThorimEncounterState const* state = ThorimStateOf(bot);
    if (!state || !state->lightningOrbLitMs)
        return 0.0f;

    uint32 const warningMs = ULDUAR_THORIM_LIGHTNING_CHARGE_WARNING_MS - ULDUAR_THORIM_ENCOUNTER_SCAN_INTERVAL_MS;
    uint32 const elapsedMs = getMSTimeDiff(state->lightningOrbLitMs, setOffMs);
    return elapsedMs < warningMs ? bot->GetSpeed(MOVE_RUN) * static_cast<float>(warningMs - elapsedMs) / 1000.0f
                                 : 0.0f;
}

bool ThorimWalkBeatsCone(Player* bot, Position const& spot, uint32 setOffMs)
{
    float reach = ThorimConeReach(bot, setOffMs);
    if (!ThorimSlowedByBlizzard(bot) && ThorimWalkUnderBlizzard(bot, *bot, spot))
        reach *= ULDUAR_THORIM_BLIZZARD_SPEED_FACTOR;

    return bot->GetExactDist2d(spot) <= reach;
}

void ThorimNoteChainLightning(ThorimEncounterState& state, Unit* boss)
{
    Spell* cast = ChainLightningCast(boss);
    if (!cast)
        return;

    int32 const remainingMs = std::max(0, cast->GetCastTimeRemaining());
    state.chainLightningEndMs = getMSTime() + static_cast<uint32>(remainingMs);
    state.chainLightningStartMs =
        state.chainLightningEndMs - static_cast<uint32>(std::max(remainingMs, cast->GetCastTime()));
}

bool ThorimChainWaitDue(ThorimEncounterState const& state, Unit* boss)
{
    return ChainLightningCast(boss) || (state.lightningOrbLitMs && !ChainLightningLanded(state) &&
                                        static_cast<int32>(ChainWaitEndMs(state) - getMSTime()) > 0);
}

uint32 ThorimChainWaitSetOff(ThorimEncounterState const& state, Unit* boss)
{
    return ChainLightningCast(boss) ? state.chainLightningEndMs : ChainWaitEndMs(state);
}

bool ThorimChainLightningLandsWithin(ThorimEncounterState const& state, Unit* boss, uint32 withinMs)
{
    if (ChainLightningCast(boss))
        return true;

    if (!state.chainLightningStartMs)
        return false;

    uint32 const now = getMSTime();
    uint32 const castMs = state.chainLightningEndMs - state.chainLightningStartMs;
    int32 const since = static_cast<int32>(now - state.chainLightningStartMs) - CHAIN_WAIT_SLACK_MS;
    return static_cast<int32>(NextChainLightningMs(state, since) + castMs - now) <= static_cast<int32>(withinMs);
}

RaidPersonalPick ThorimPersonalDefensive(Player* bot)
{
    RaidPredictedHit hit;
    return GetRaidPersonalDefensive(AiOf(bot), ULDUAR_THORIM_DEFENSIVE_SCOPE,
                                    LightningChargeHit(bot, hit) ? &hit : nullptr);
}

bool CastThorimPersonalDefensive(Player* bot)
{
    RaidPersonalPick const pick = ThorimPersonalDefensive(bot);
    if (!pick)
        return false;

    bot->InterruptNonMeleeSpells(false);
    return pick.consumable ? AiOf(bot)->DoSpecificAction(pick.consumable, Event(), true)
                           : AiOf(bot)->CastSpell(pick.spellId, bot);
}
}
