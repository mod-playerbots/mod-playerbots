/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisState.h"
#include "IgnisStateWrite.h"
#include "Player.h"
#include "Timer.h"

namespace UldIgnis
{
namespace
{
constexpr uint32 IGNIS_STATE_STALE_MS = 1000;
}

RaidInstanceState<IgnisState> ignisStates;

IgnisState const* StateOf(Player* bot)
{
    IgnisState const* state = bot->GetInstanceId() ? ignisStates.Find(bot->GetInstanceId()) : nullptr;
    bool const fresh =
        state && state->refreshMs && getMSTimeDiff(state->refreshMs, getMSTime()) <= IGNIS_STATE_STALE_MS;
    return fresh ? state : nullptr;
}
}
