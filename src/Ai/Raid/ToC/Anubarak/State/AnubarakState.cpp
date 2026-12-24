/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AnubarakState.h"

#include "AnubarakCommon.h"
#include "AnubarakDodge.h"
#include "AnubarakSpheres.h"
#include "AnubarakStateWrite.h"
#include "Creature.h"
#include "Player.h"
#include "Playerbots.h"
#include "Timer.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCAnubarak
{
namespace
{
constexpr uint32 ANUBARAK_STATE_STALE_MS = 1000;

bool Fresh(bool valid, uint32 ms) { return valid && getMSTimeDiff(ms, getMSTime()) <= ANUBARAK_STATE_STALE_MS; }

AnubarakState* LiveState(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!InToCInstance(bot) || !AnubarakEngaged(botAI) || !GetAnubarak(bot))
        return nullptr;

    AnubarakState* state = anubarakStates.Find(bot->GetInstanceId());
    return state && Fresh(state->phaseMemoValid, state->phaseMemoMs) ? state : nullptr;
}
}

RaidInstanceState<AnubarakState> anubarakStates;

AnubarakState const* StateOf(PlayerbotAI* botAI) { return LiveState(botAI); }

AnubarakState const* LatchesOf(Player* player)
{
    if (!InToCInstance(player))
        return nullptr;

    if (PlayerbotAI* botAI = GET_PLAYERBOT_AI(player))
        return StateOf(botAI);

    AnubarakState const* state = anubarakStates.Find(player->GetInstanceId());
    return state && Fresh(state->phaseMemoValid, state->phaseMemoMs) ? state : nullptr;
}

AnubarakState const* SweepOf(Player* bot)
{
    AnubarakState const* state = InToCInstance(bot) ? anubarakStates.Find(bot->GetInstanceId()) : nullptr;
    return state && Fresh(state->sweepMemoValid, state->sweepMemoMs) ? state : nullptr;
}

AnubarakMine* Mine(Player* self)
{
    AnubarakState* state = InToCInstance(self) ? anubarakStates.Find(self->GetInstanceId()) : nullptr;
    return state ? &state->mine[self->GetGUID()] : nullptr;
}

AnubarakMine const* MineOf(Player* self)
{
    AnubarakState const* state = InToCInstance(self) ? anubarakStates.Find(self->GetInstanceId()) : nullptr;
    if (!state)
        return nullptr;

    auto const mine = state->mine.find(self->GetGUID());
    return mine != state->mine.end() ? &mine->second : nullptr;
}

void SetAnubarakDodgeHold(Player* bot, Position const& spot)
{
    AnubarakState* state = bot ? LiveState(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state || !GetPursuingSpike(bot))
        return;

    Player* kiter = GetSpikeTarget(bot);
    DodgeHold& hold = state->mine[bot->GetGUID()].dodgeHold.emplace();
    hold.spot = spot;
    hold.home = DodgeHome(bot);
    hold.kiter = kiter ? kiter->GetGUID() : ObjectGuid::Empty;
    hold.setMs = getMSTime();
    hold.arrived = false;
}

bool ClaimAnubarakChamberTrigger(Player* bot)
{
    if (!InToCInstance(bot))
        return false;

    AnubarakState& state = anubarakStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();
    if (state.chamberTriggerSent && getMSTimeDiff(state.chamberTriggerMs, now) < ANUBARAK_CHAMBER_TRIGGER_RESEND_MS)
        return false;

    state.chamberTriggerSent = true;
    state.chamberTriggerMs = now;
    return true;
}

void ClearAnubarakDrag(Player* bot)
{
    AnubarakMine* mine = Mine(bot);
    if (mine && mine->drag.valid && mine->drag.tank == bot->GetGUID())
        mine->drag = DragLegLatch();
}

void NoteAnubarakStopFailed(Player* bot)
{
    AnubarakState* state = bot ? LiveState(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state)
        return;

    AnubarakMine& mine = state->mine[bot->GetGUID()];
    mine.stopFailed = true;
    mine.stopFailedMs = getMSTime();
    state->strikeMemoValid = false;
}

void TrackAnubarakGripCast(Player* bot, Creature* sphere, uint8 side)
{
    AnubarakState* state = bot && sphere && side < 2 ? LiveState(GET_PLAYERBOT_AI(bot)) : nullptr;
    if (!state)
        return;

    state->dutyMemoValid = false;
    GripCast& cast = state->grips[side];
    GripRelay& relay = state->relays[side];
    bool const relayLink = relay.dk == bot->GetGUID() && cast.valid && cast.landed && cast.sphere == sphere->GetGUID();
    cast.prevDk = relayLink ? cast.dk : ObjectGuid::Empty;
    cast.prevFrom = relayLink ? cast.from : Position();
    cast.relayLink = relayLink;
    cast.valid = true;
    cast.dk = bot->GetGUID();
    cast.sphere = sphere->GetGUID();
    cast.castMs = getMSTime();
    cast.from = bot->GetPosition();
    cast.landed = false;
    cast.startDist = bot->GetExactDist(sphere);

    if (relay.dk == bot->GetGUID())
        relay = GripRelay();

    RefreshDuties(bot, state);
}
}
