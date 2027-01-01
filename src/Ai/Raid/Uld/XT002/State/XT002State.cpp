/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002State.h"
#include "Player.h"
#include "Timer.h"
#include "XT002StateWrite.h"

namespace UldXT002
{
namespace
{
constexpr uint32 XT002_STATE_STALE_MS = 1000;
}

RaidInstanceState<XT002State> xt002States;

XT002State const* StateOf(Player* bot)
{
    XT002State const* state = bot->GetInstanceId() ? xt002States.Find(bot->GetInstanceId()) : nullptr;
    bool const fresh =
        state && state->refreshMs && getMSTimeDiff(state->refreshMs, getMSTime()) <= XT002_STATE_STALE_MS;
    return fresh ? state : nullptr;
}

XT002Mine& MineOf(Player* bot) { return xt002States.For(bot->GetInstanceId()).mine[bot->GetGUID()]; }

bool Latched(Player* bot, XT002Latch latch)
{
    XT002State const* state = StateOf(bot);
    return state && (state->*latch).count(bot->GetGUID());
}

bool Relatch(Player* bot, XT002Latch latch, bool on)
{
    if (on == Latched(bot, latch))
        return on;

    GuidUnorderedSet& held = xt002States.For(bot->GetInstanceId()).*latch;
    if (on)
        held.insert(bot->GetGUID());
    else
        held.erase(bot->GetGUID());

    return on;
}
}
