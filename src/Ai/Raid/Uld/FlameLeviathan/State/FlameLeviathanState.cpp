/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanStateWrite.h"
#include "RaidInstanceState.h"

namespace UldFlameLeviathan
{
namespace
{
constexpr uint32 ULDUAR_FL_STATE_STALE_MS = 1000;

RaidInstanceState<FlameLeviathanState> states;
}

FlameLeviathanState& WritableState(Player* bot) { return states.For(bot->GetInstanceId()); }

FlameLeviathanState const* StateOf(Player* member)
{
    FlameLeviathanState const* state = member->GetInstanceId() ? states.Find(member->GetInstanceId()) : nullptr;
    bool const fresh =
        state && state->scanMs && getMSTimeDiff(state->scanMs, getMSTime()) <= ULDUAR_FL_STATE_STALE_MS;
    return fresh ? state : nullptr;
}

FlameLeviathanMine& Mine(Player* bot) { return WritableState(bot).mine[bot->GetGUID()]; }

void ClaimVentChannel(Player* bot) { WritableState(bot).ventClaimedBy = bot->GetGUID(); }

void ClaimSeat(Player* bot, Unit* demolisher)
{
    FlameLeviathanState& state = WritableState(bot);
    state.seatClaims.insert(bot->GetGUID());
    state.pull.claimMs[bot->GetGUID()] = getMSTime();
    state.origin[bot->GetGUID()] = demolisher->GetGUID();
    FlameLeviathanSends& sends = state.pull.catapultSends[demolisher->GetGUID()];
    ++sends.count;
    sends.last = ++state.pull.catapultSendSeq;
}

void TakeCrate(Player* bot, Unit* demolisher, Unit* crate, uint32 flightMs)
{
    FlameLeviathanState& state = WritableState(bot);
    state.cratesTaken.insert(crate->GetGUID());
    state.pull.crateFlights[demolisher->GetGUID()] = {getMSTime(), flightMs};
}
}
