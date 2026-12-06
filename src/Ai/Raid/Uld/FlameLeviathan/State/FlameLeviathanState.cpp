/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanState.h"

#include "FlameLeviathanStateWrite.h"
#include "Player.h"
#include "RaidInstanceState.h"
#include "Timer.h"
#include "Unit.h"

namespace UldFlameLeviathan
{
namespace
{
constexpr uint32 ULDUAR_FL_STATE_STALE_MS = 1000;
}

RaidInstanceState<FlameLeviathanState> flStates;

FlameLeviathanState& FlameLeviathanStateFor(Player* bot) { return flStates.For(bot->GetInstanceId()); }

FlameLeviathanState const* FlameLeviathanStateOf(Player* bot)
{
    FlameLeviathanState const* state = bot && bot->GetInstanceId() ? flStates.Find(bot->GetInstanceId()) : nullptr;
    if (!state || !state->scanMs || getMSTimeDiff(state->scanMs, getMSTime()) > ULDUAR_FL_STATE_STALE_MS)
        return nullptr;

    return state;
}

void FlameLeviathanClaimVentChannel(Player* bot)
{
    if (bot)
        FlameLeviathanStateFor(bot).ventClaimedBy = bot->GetGUID();
}

void FlameLeviathanClaimSeat(Player* bot, Unit* demolisher)
{
    if (!bot || !demolisher)
        return;

    FlameLeviathanState& state = FlameLeviathanStateFor(bot);
    state.seatClaims.insert(bot->GetGUID());
    state.claimMs[bot->GetGUID()] = getMSTime();
    state.origin[bot->GetGUID()] = demolisher->GetGUID();
    ++state.catapultSends[demolisher->GetGUID()];
    state.catapultLastSend[demolisher->GetGUID()] = ++state.catapultSendSeq;
}

void FlameLeviathanTakeCrate(Player* bot, Unit* crate)
{
    FlameLeviathanStateFor(bot).cratesTaken.insert(crate->GetGUID());
}
}
