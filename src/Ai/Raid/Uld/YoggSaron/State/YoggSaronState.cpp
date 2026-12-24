/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronState.h"

#include <iterator>
#include <string>

#include "Object.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "Unit.h"
#include "YoggSaronNova.h"
#include "YoggSaronRoar.h"
#include "YoggSaronStateWrite.h"
#include "YoggSaronTanks.h"

namespace UldYoggSaron
{
namespace
{
constexpr uint32 YOGG_SARON_STATE_STALE_MS = 2000;
}

RaidInstanceState<YoggSaronEncounterState> yoggSaronStates;

YoggSaronEncounterState const* YoggSaronStateOf(WorldObject const* object)
{
    if (!object || !object->GetInstanceId())
        return nullptr;

    YoggSaronEncounterState const* state = yoggSaronStates.Find(object->GetInstanceId());
    if (!state || !state->tickMs || getMSTimeDiff(state->tickMs, getMSTime()) > YOGG_SARON_STATE_STALE_MS)
        return nullptr;

    return state;
}

YoggSaronMine& Mine(Player* self) { return yoggSaronStates.For(self->GetInstanceId()).mine[self->GetGUID()]; }

YoggSaronMine const* MineOf(Player* self)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(self);
    if (!state)
        return nullptr;

    auto const mine = state->mine.find(self->GetGUID());
    return mine != state->mine.end() ? &mine->second : nullptr;
}

void YoggSaronNoteBrainLinkPair(Unit* owner, Unit* partner)
{
    if (!owner || !partner || owner == partner)
        return;

    uint32 const now = getMSTime();
    std::vector<YoggSaronBrainLinkPair>& pairs = yoggSaronStates.For(owner->GetInstanceId()).brainLinkPairs;

    for (YoggSaronBrainLinkPair& pair : pairs)
    {
        if (pair.owner == owner->GetGUID())
        {
            pair.partner = partner->GetGUID();
            pair.seenMs = now;
            return;
        }
    }

    pairs.push_back(YoggSaronBrainLinkPair{owner->GetGUID(), partner->GetGUID(), now});
}

void YoggSaronNoteGuardianDeath(Unit* guardian)
{
    if (!guardian)
        return;

    yoggSaronStates.For(guardian->GetInstanceId()).lastGuardianDeathMs = getMSTime();
}

void NoteYoggSaronBeaconTaunt(Player* bot)
{
    for (auto& [guid, drag] : yoggSaronStates.For(bot->GetInstanceId()).beaconDrags)
        if (drag.dragger == bot->GetGUID())
        {
            drag.tauntMs = getMSTime();
            drag.hiddenMs = 0;
        }
}

void ClaimYoggSaronBeaconDrag(Player* bot, ObjectGuid guardian, uint8 lane)
{
    yoggSaronStates.For(bot->GetInstanceId()).beaconDrags[guardian] = {bot->GetGUID(), 0, lane, 0};
}

bool ClaimYoggSaronBeaconExternal(PlayerbotAI* botAI, Player* victim)
{
    if (!victim)
        return false;

    YoggSaronEncounterState& state = yoggSaronStates.For(botAI->GetBot()->GetInstanceId());
    uint32 const now = getMSTime();

    auto const claim = state.beaconExternalClaims.find(victim->GetGUID());
    if (claim != state.beaconExternalClaims.end() &&
        getMSTimeDiff(claim->second, now) < ULDUAR_YOGG_SARON_BEACON_EXTERNAL_CLAIM_MS)
        return false;

    state.beaconExternalClaims[victim->GetGUID()] = now;

    return true;
}

void ClaimYoggSaronTankSwap(PlayerbotAI* botAI, Player* holder)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState& state = yoggSaronStates.For(bot->GetInstanceId());
    if (!holder || YoggSaronTankSwapLive(bot, state))
        return;

    state.tankSwap = {holder->GetGUID(), bot->GetGUID(), getMSTime()};
}

bool ClaimYoggSaronTankLayOnHands(PlayerbotAI* botAI, Player* tank)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState& state = yoggSaronStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();

    auto const claim = state.tankLohClaims.find(tank->GetGUID());
    if (claim != state.tankLohClaims.end() && claim->second.first != bot->GetGUID() &&
        getMSTimeDiff(claim->second.second, now) < ULDUAR_YOGG_SARON_TANK_LOH_CLAIM_MS)
        return false;

    state.tankLohClaims[tank->GetGUID()] = {bot->GetGUID(), now};

    return true;
}

bool ClaimYoggSaronRoar(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    YoggSaronEncounterState& state = yoggSaronStates.For(bot->GetInstanceId());
    if (!state.lastRoarMs || !YoggSaronRoarCasting(botAI))
        return false;

    if (state.roarClaimKey == state.lastRoarMs)
        return state.roarClaimOwner == bot->GetGUID();

    if (YoggSaronRoarPaladin(botAI) != bot &&
        getMSTimeDiff(state.lastRoarMs, getMSTime()) < ULDUAR_YOGG_SARON_ROAR_HANDOFF_MS)
        return false;

    state.roarClaimKey = state.lastRoarMs;
    state.roarClaimOwner = bot->GetGUID();

    return true;
}

void NoteYoggSaronTankRebirth(Player* bot)
{
    YoggSaronEncounterState& state = yoggSaronStates.For(bot->GetInstanceId());
    YoggSaronMine& mine = state.mine[bot->GetGUID()];
    if (mine.tankRebirthPhase2Ms != state.phase2StartMs)
    {
        mine.tankRebirthPhase2Ms = state.phase2StartMs;
        mine.tankRebirthTries = 0;
    }

    mine.tankRebirthMs = getMSTime();
    ++mine.tankRebirthTries;
}

void ClaimYoggSaronInterrupt(Player* bot, Unit* caster)
{
    YoggSaronEncounterState& state = yoggSaronStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();

    for (auto it = state.interruptClaims.begin(); it != state.interruptClaims.end();)
        it = getMSTimeDiff(it->second.second, now) >= ULDUAR_YOGG_SARON_INTERRUPT_CLAIM_MS
                 ? state.interruptClaims.erase(it)
                 : std::next(it);

    state.interruptClaims[caster->GetGUID()] = {bot->GetGUID(), now};
}

bool ClaimYoggSaronNovaExternal(PlayerbotAI* botAI)
{
    ObjectGuid const guardian = NovaGuardian(botAI->GetBot());
    if (!guardian)
        return false;

    YoggSaronEncounterState& state = yoggSaronStates.For(botAI->GetBot()->GetInstanceId());

    uint32 const now = getMSTime();
    uint32& claimed = state.novaClaims[guardian];
    if (claimed && getMSTimeDiff(claimed, now) < ULDUAR_YOGG_SARON_NOVA_WINDOW_MS)
        return false;

    claimed = now;

    return true;
}

bool ClaimYoggSaronNovaWindow(Player* bot)
{
    ObjectGuid const guardian = NovaGuardian(bot);
    if (!guardian)
        return false;

    YoggSaronEncounterState& state = yoggSaronStates.For(bot->GetInstanceId());

    auto const held = state.novaCovers.find(guardian);
    if (held != state.novaCovers.end() &&
        getMSTimeDiff(held->second.second, getMSTime()) < ULDUAR_YOGG_SARON_NOVA_WINDOW_MS)
        return held->second.first == bot->GetGUID();

    state.novaCovers[guardian] = {bot->GetGUID(), getMSTime()};

    return true;
}

bool ClaimYoggSaronSqueezeRescue(PlayerbotAI* botAI, Player* victim)
{
    if (!victim)
        return false;

    YoggSaronEncounterState& state = yoggSaronStates.For(botAI->GetBot()->GetInstanceId());

    uint32 const now = getMSTime();
    uint32& claimed = state.squeezeClaims[victim->GetGUID()];
    if (claimed && getMSTimeDiff(claimed, now) < ULDUAR_YOGG_SARON_SQUEEZE_CLAIM_MS)
        return false;

    claimed = now;

    return true;
}
}
