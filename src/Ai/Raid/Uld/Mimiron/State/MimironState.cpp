/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironState.h"
#include "Creature.h"
#include "MimironStateWrite.h"
#include "RaidEncounter.h"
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
    if (!bot->GetInstanceId() || !BossStateGateLive(AiOf(bot), ULD_BOSS_MIMIRON))
        return nullptr;

    MimironState const* state = mimironStates.Find(bot->GetInstanceId());
    if (!state || !state->scanMs || GetMSTimeDiffToNow(state->scanMs) > MIMIRON_SCAN_STALE_MS)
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

bool SprayRests(Player* bot, Creature* fireBot)
{
    MimironState const* state = MimironStateOf(bot);
    if (!state)
        return false;

    auto const sprayed = state->sprayedMs.find(fireBot->GetGUID());
    return sprayed != state->sprayedMs.end() &&
           GetMSTimeDiffToNow(sprayed->second) < ULDUAR_MIMIRON_FIREBOT_SPRAY_REST_MS;
}

bool ClaimMimironPlasmaWindow(Player* bot)
{
    MimironFightState& state = StateFor(bot).fight;
    if (!ScanDue(state.plasmaWindowMs, ULDUAR_MIMIRON_PLASMA_WINDOW_MS))
        return state.plasmaClaimedBy == bot->GetGUID();

    state.plasmaWindowMs = getMSTime();
    state.plasmaClaimedBy = bot->GetGUID();
    return true;
}

void NoteMimironCoreCorpse(Player* bot, ObjectGuid corpse) { StateFor(bot).fight.coreCorpses.insert(corpse); }

void NoteMimironCoreSpent(Player* bot)
{
    StateFor(bot).fight.coreSpentMs = getMSTime();
    Mine(bot).coreChain = true;
}

void EndMimironCoreChain(Player* bot) { Mine(bot).coreChain = false; }

void NoteMimironSacrifice(Player* bot, uint8 slot)
{
    MimironFightState& state = StateFor(bot).fight;
    state.sacrificesSpent |= 1 << slot;
}

void NoteMimironSpray(Unit* fireBot)
{
    mimironStates.For(fireBot->GetInstanceId()).sprayedMs[fireBot->GetGUID()] = getMSTime();
}

void NoteMimironFireDodge(Player* bot) { Mine(bot).fireDodgeMs = getMSTime(); }

void NoteMimironFlamesBooking(Player* bot, uint32 bookedMs) { Mine(bot).flamesBookingMs = bookedMs; }

void NoteMimironEscape(Player* bot, Position const& to, uint32 bookedMs)
{
    MimironMine& mine = Mine(bot);
    mine.escapeTo = to;
    mine.escapeBookingMs = bookedMs;
}

void NoteMimironLeg(Player* bot, MimironLeg const& leg) { Mine(bot).leg = leg; }
}
