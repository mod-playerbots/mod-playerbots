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

XT002State const* XT002StateOf(Player* bot)
{
    XT002State const* state = bot && bot->GetInstanceId() ? xt002States.Find(bot->GetInstanceId()) : nullptr;
    if (!state || !state->refreshMs || getMSTimeDiff(state->refreshMs, getMSTime()) > XT002_STATE_STALE_MS)
        return nullptr;

    return state;
}

void SetXT002Braked(Player* bot, bool braked)
{
    XT002State& state = xt002States.For(bot->GetInstanceId());
    if (braked)
        state.braked.insert(bot->GetGUID());
    else
        state.braked.erase(bot->GetGUID());
}

void SetXT002HomeWalk(Player* bot, bool walking)
{
    XT002State& state = xt002States.For(bot->GetInstanceId());
    if (walking)
        state.homeWalk.insert(bot->GetGUID());
    else
        state.homeWalk.erase(bot->GetGUID());
}
}
