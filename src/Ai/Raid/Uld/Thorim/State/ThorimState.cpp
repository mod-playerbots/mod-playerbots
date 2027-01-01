/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ThorimState.h"
#include "RaidInstanceState.h"
#include "Timer.h"
#include <utility>

namespace UldThorim
{
namespace
{
RaidInstanceState<ThorimEncounterState> thorimStates;

ThorimEncounterState* FindThorimState(Player const* bot)
{
    struct Look
    {
        uint32 instanceId = 0;
        uint32 tick = 0;
        ThorimEncounterState* state = nullptr;
    };

    thread_local Look last;
    uint32 const instanceId = bot->GetInstanceId();
    if (!last.state || last.instanceId != instanceId || last.tick != WorldTick())
        last = {instanceId, WorldTick(), instanceId ? thorimStates.Find(instanceId) : nullptr};

    return last.state;
}

ObjectGuid GuidOf(ObjectGuid guid) { return guid; }

template <class V>
ObjectGuid GuidOf(std::pair<ObjectGuid const, V> const& entry)
{
    return entry.first;
}

template <class Assignments>
void Unassign(Assignments& assignments)
{
    std::vector<ObjectGuid> guids;
    for (auto const& entry : assignments)
        guids.push_back(GuidOf(entry));

    for (ObjectGuid guid : guids)
        assignments.erase(guid);
}

template <class... Values>
void ForgetAll(Values&... values)
{
    ((values = Values()), ...);
}
}

ThorimEncounterState const* ThorimStateOf(Player const* bot)
{
    ThorimEncounterState* state = FindThorimState(bot);
    if (!state || state->freshTick == WorldTick())
        return state;

    if (!state->refreshMs || getMSTimeDiff(state->refreshMs, getMSTime()) > ULDUAR_THORIM_STATE_STALE_MS)
        return nullptr;

    state->freshTick = WorldTick();
    return state;
}

ThorimEncounterState& WriteThorimState(Player const* bot)
{
    ThorimEncounterState* state = FindThorimState(bot);
    return state ? *state : thorimStates.For(bot->GetInstanceId());
}

Unit* KnownThorim(Player* bot)
{
    if (!ThorimStateOf(bot))
        return nullptr;

    ThorimEncounterState& state = WriteThorimState(bot);
    if (state.bossTick != WorldTick() || !state.boss->IsInWorld() || !state.boss->IsAlive())
    {
        state.boss = LivingUnit(bot, state.bossGuid);
        state.bossTick = state.boss ? WorldTick() : 0;
    }

    return state.boss;
}

ThorimMine& Mine(Player* self) { return WriteThorimState(self).mine[self->GetGUID()]; }

ThorimMine const* MineOf(Player const* self)
{
    ThorimEncounterState const* state = ThorimStateOf(self);
    return state ? Known(state->mine, self->GetGUID()) : nullptr;
}

ThorimSquad SquadOf(ThorimEncounterState const& state, Player const* member)
{
    uint8 const* squad = Known(state.squads, member->GetGUID());
    return squad ? static_cast<ThorimSquad>(*squad) : ThorimSquad::Arena;
}

bool ScanDue(uint32& scannedMs, uint32 intervalMs)
{
    if (scannedMs && GetMSTimeDiffToNow(scannedMs) < intervalMs)
        return false;

    scannedMs = getMSTime();
    return true;
}

bool ThorimFollowMasterStripped(Player* bot)
{
    ThorimEncounterState const* state = FindThorimState(bot);
    return state && state->followMasterStripped.count(bot->GetGUID());
}

bool ThorimFollowMasterRestoreDue(Player* bot)
{
    return ThorimFollowMasterStripped(bot) && FindThorimState(bot)->resetDone.count(bot->GetGUID());
}

void StripThorimFollow(Player* bot)
{
    if (!AiOf(bot)->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT))
        return;

    AiOf(bot)->ChangeStrategy("-follow", BotState::BOT_STATE_NON_COMBAT);
    WriteThorimState(bot).followMasterStripped.insert(bot->GetGUID());
}

bool RestoreThorimFollow(Player* bot)
{
    if (!ThorimFollowMasterStripped(bot))
        return false;

    if (!AiOf(bot)->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT))
        AiOf(bot)->ChangeStrategy("+follow", BotState::BOT_STATE_NON_COMBAT);

    WriteThorimState(bot).followMasterStripped.erase(bot->GetGUID());
    return false;
}

void ResetThorimEncounterState(PlayerbotAI* botAI)
{
    ThorimEncounterState* state = FindThorimState(botAI->GetBot());
    if (!state)
        return;

    Unassign(state->meleeSlots);
    Unassign(state->ringArrived);
    Unassign(state->ringStepped);
    Unassign(state->barrierBailing);
    Unassign(state->arenaAnchorArrived);
    Unassign(state->orbEscapes);
    Unassign(state->petRecalls);
    Unassign(state->balconyStep);
    Unassign(state->dpsTargets);
    Unassign(state->rangedSlots);
    Unassign(state->openingSlots);
    Unassign(state->balconyHoldSlots);
    Unassign(state->openingReleased);
    Unassign(state->gauntletUnreachable);

    state->resetDone = {state->followMasterStripped.begin(), state->followMasterStripped.end()};
    state->squads.clear();
    ForgetAll(state->balconyRelease, state->runicSmashSide, state->packSeekMob, state->leverPulled,
              state->chargedOrbGuid, state->lightningOrbGuid, state->giantClimb, state->squadsAssigned,
              state->sifJoined, state->marksCleared, state->phase2StartMs, state->unreachable,
              state->holdExternalCaster, state->handCaster, state->handReserve, state->handReserveNext);
    PredictiveHealing::Stop(state->prediction);
    static_cast<ThorimPull&>(*state) = {};
}
}
