/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironState.h"

#include "MimironStateWrite.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidEncounter.h"
#include "Timer.h"
#include "UldEncounterGate.h"

namespace UldMimiron
{
namespace
{
constexpr uint32 MIMIRON_SCAN_STALE_MS = 1000;

MimironState& StateFor(Player* bot) { return mimironStates.For(bot->GetInstanceId()); }

MimironMine& Mine(Player* self) { return StateFor(self).mine[self->GetGUID()]; }
}

RaidInstanceState<MimironState> mimironStates;

MimironState const* MimironStateOf(Player* bot)
{
    PlayerbotAI* botAI = bot ? GET_PLAYERBOT_AI(bot) : nullptr;
    if (!botAI || !bot->GetInstanceId() || !BossStateGateLive(botAI, ULD_BOSS_MIMIRON))
        return nullptr;

    MimironState const* state = mimironStates.Find(bot->GetInstanceId());
    if (!state || !state->tick.scanMs || GetMSTimeDiffToNow(state->tick.scanMs) > MIMIRON_SCAN_STALE_MS)
        return nullptr;

    return state;
}

MimironMine const* MineOf(Player* self)
{
    MimironState const* state = MimironStateOf(self);
    if (!state)
        return nullptr;

    auto const mine = state->mine.find(self->GetGUID());
    return mine != state->mine.end() ? &mine->second : nullptr;
}

bool ClaimMimironPlasmaWindow(Player* bot)
{
    if (!bot)
        return false;

    MimironFightState& state = StateFor(bot).fight;
    if (state.plasmaWindowMs &&
        GetMSTimeDiffToNow(state.plasmaWindowMs) < ULDUAR_MIMIRON_PLASMA_WINDOW_MS)
        return state.plasmaClaimedBy == bot->GetGUID();

    state.plasmaWindowMs = getMSTime();
    state.plasmaClaimedBy = bot->GetGUID();
    return true;
}

void NoteMimironCoreCorpse(Player* bot, ObjectGuid corpse) { StateFor(bot).fight.coreCorpses.insert(corpse); }

void NoteMimironCoreSpent(Player* bot)
{
    if (bot)
        StateFor(bot).fight.coreSpentMs = getMSTime();
}

void NoteMimironFireDodge(Player* bot)
{
    if (!bot)
        return;

    Mine(bot).fireDodgeMs = getMSTime();
}

void NoteMimironFlamesBooking(Player* bot, uint32 bookedMs)
{
    if (!bot)
        return;

    Mine(bot).flamesBookingMs = bookedMs;
}
}
