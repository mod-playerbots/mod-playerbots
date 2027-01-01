/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronState.h"
#include "Object.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidFight.h"
#include "Timer.h"
#include "Unit.h"
#include "YoggSaronNova.h"
#include "YoggSaronRoar.h"
#include "YoggSaronStateWrite.h"
#include "YoggSaronTanks.h"
#include <algorithm>
#include <utility>

namespace UldYoggSaron
{
RaidInstanceState<YoggSaronEncounterState> yoggSaronStates;

namespace
{
YoggSaronEncounterState& StateFor(WorldObject const* object) { return yoggSaronStates.For(object->GetInstanceId()); }

bool Held(uint32 claimedMs, uint32 holdMs) { return claimedMs && getMSTimeDiff(claimedMs, getMSTime()) < holdMs; }

bool Take(uint32& claimedMs, uint32 holdMs)
{
    if (Held(claimedMs, holdMs))
        return false;

    claimedMs = getMSTime();
    return true;
}
}

YoggSaronEncounterState const* YoggSaronStateOf(WorldObject const* object)
{
    constexpr uint32 staleMs = 2000;
    YoggSaronEncounterState const* state =
        object && object->GetInstanceId() ? yoggSaronStates.Find(object->GetInstanceId()) : nullptr;
    return state && state->tickMs && getMSTimeDiff(state->tickMs, getMSTime()) <= staleMs ? state : nullptr;
}

YoggSaronMine& Mine(Player* self) { return StateFor(self).mine[self->GetGUID()]; }

YoggSaronMine const* MineOf(Player* self)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(self);
    if (!state)
        return nullptr;

    auto const mine = state->mine.find(self->GetGUID());
    return mine != state->mine.end() ? &mine->second : nullptr;
}

void YoggSaronForgetPull(PlayerbotAI* botAI)
{
    YoggSaronEncounterState* state = yoggSaronStates.Find(botAI->GetBot()->GetInstanceId());
    if (!state)
        return;

    state->handoverStartMs = 0;
    state->handoverRingMs = 0;
    for (auto& [guid, mine] : state->mine)
    {
        YoggSaronMine next;
        next.hushed = std::move(mine.hushed);
        next.petToggled = mine.petToggled;
        next.petToggledMs = mine.petToggledMs;
        next.floor = mine.floor;
        mine = std::move(next);
    }
}

YoggSaronRoom YoggSaronFloorOf(Player* bot)
{
    YoggSaronEncounterState const* state =
        bot->GetInstanceId() ? yoggSaronStates.Find(bot->GetInstanceId()) : nullptr;
    if (!state)
        return YOGG_SARON_ROOM_ARENA;

    auto const mine = state->mine.find(bot->GetGUID());
    return mine != state->mine.end() ? mine->second.floor : YOGG_SARON_ROOM_ARENA;
}

void YoggSaronNoteBrainLinkPair(Unit* owner, Unit* partner)
{
    if (!owner || !partner || owner == partner)
        return;

    std::vector<YoggSaronBrainLinkPair>& pairs = StateFor(owner).brainLinkPairs;
    auto const known = std::ranges::find(pairs, owner->GetGUID(), &YoggSaronBrainLinkPair::owner);
    YoggSaronBrainLinkPair& pair = known != pairs.end() ? *known : pairs.emplace_back();
    pair = {owner->GetGUID(), partner->GetGUID(), getMSTime()};
}

void YoggSaronNoteGuardianDeath(Unit* guardian)
{
    if (guardian)
        StateFor(guardian).lastGuardianDeathMs = getMSTime();
}

void NoteYoggSaronBeaconTaunt(Player* bot)
{
    for (auto& [guid, drag] : StateFor(bot).beaconDrags)
        if (drag.dragger == bot->GetGUID())
        {
            drag.tauntMs = getMSTime();
            drag.hiddenMs = 0;
        }
}

void ClaimYoggSaronBeaconDrag(Player* bot, ObjectGuid guardian, uint8 lane)
{
    StateFor(bot).beaconDrags[guardian] = {bot->GetGUID(), 0, lane, 0};
}

bool ClaimYoggSaronBeaconExternal(Player* bot, Player* victim)
{
    return victim && Take(StateFor(bot).beaconExternalClaims[victim->GetGUID()],
                          ULDUAR_YOGG_SARON_BEACON_EXTERNAL_CLAIM_MS);
}

void ClaimYoggSaronTankSwap(Player* bot, Player* holder)
{
    YoggSaronEncounterState& state = StateFor(bot);
    if (!holder || YoggSaronTankSwapLive(bot, state))
        return;

    state.tankSwap = {holder->GetGUID(), bot->GetGUID(), getMSTime()};
}

bool ClaimYoggSaronTankLayOnHands(Player* bot, Player* tank)
{
    auto& [caster, claimedMs] = StateFor(bot).tankLohClaims[tank->GetGUID()];
    if (caster != bot->GetGUID() && Held(claimedMs, ULDUAR_YOGG_SARON_TANK_LOH_CLAIM_MS))
        return false;

    caster = bot->GetGUID();
    claimedMs = getMSTime();
    return true;
}

bool ClaimYoggSaronRoar(Player* bot)
{
    YoggSaronEncounterState& state = StateFor(bot);
    if (!state.lastRoarMs || !YoggSaronRoarCasting(bot))
        return false;

    if (state.roarClaimKey == state.lastRoarMs)
        return state.roarClaimOwner == bot->GetGUID();

    if (YoggSaronRoarPaladin(bot) != bot && Held(state.lastRoarMs, ULDUAR_YOGG_SARON_ROAR_HANDOFF_MS))
        return false;

    state.roarClaimKey = state.lastRoarMs;
    state.roarClaimOwner = bot->GetGUID();
    return true;
}

void NoteYoggSaronTankRebirth(Player* bot)
{
    uint32 const phase2StartMs = StateFor(bot).phase2StartMs;
    YoggSaronMine& mine = Mine(bot);
    if (mine.tankRebirthPhase2Ms != phase2StartMs)
    {
        mine.tankRebirthPhase2Ms = phase2StartMs;
        mine.tankRebirthTries = 0;
    }

    mine.tankRebirthMs = getMSTime();
    ++mine.tankRebirthTries;
}

void ClaimYoggSaronInterrupt(Player* bot, Unit* caster)
{
    auto& claims = StateFor(bot).interruptClaims;
    uint32 const now = getMSTime();
    std::erase_if(claims, [now](auto const& claim)
                  { return getMSTimeDiff(claim.second.second, now) >= ULDUAR_YOGG_SARON_INTERRUPT_CLAIM_MS; });
    claims[caster->GetGUID()] = {bot->GetGUID(), now};
}

bool ClaimYoggSaronNovaExternal(Player* bot)
{
    ObjectGuid const guardian = NovaGuardian(bot);
    return guardian && Take(StateFor(bot).novaClaims[guardian], ULDUAR_YOGG_SARON_NOVA_WINDOW_MS);
}

bool ClaimYoggSaronNovaWindow(Player* bot)
{
    ObjectGuid const guardian = NovaGuardian(bot);
    if (!guardian)
        return false;

    auto& [owner, claimedMs] = StateFor(bot).novaCovers[guardian];
    if (Take(claimedMs, ULDUAR_YOGG_SARON_NOVA_WINDOW_MS))
        owner = bot->GetGUID();

    return owner == bot->GetGUID();
}

bool ClaimYoggSaronSqueezeRescue(Player* bot, Player* victim)
{
    return victim && Take(StateFor(bot).squeezeClaims[victim->GetGUID()], ULDUAR_YOGG_SARON_SQUEEZE_CLAIM_MS);
}

void NoteYoggSaronAreaShout(Player* bot)
{
    YoggSaronEncounterState::AreaTaunt& area = StateFor(bot).areaTaunt;
    area = YoggSaronEncounterState::AreaTaunt();
    area.holder = bot->GetGUID();
    area.shoutMs = getMSTime();
}

void NoteYoggSaronHealAhead(Player* healer, PredictiveHealing::HealAhead const& plan)
{
    PredictiveHealing::NoteAheadCast(StateFor(healer).prediction, healer, plan);
}

void NoteYoggSaronSpikeHeal(Player* healer)
{
    PredictiveHealing::NoteSpikeCast(StateFor(healer).prediction, healer);
}
}
