/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirState.h"
#include "HodirStateWrite.h"
#include "Player.h"

namespace UldHodir
{
RaidInstanceState<HodirState> hodirStates;

HodirState const& StateOf(Player* bot)
{
    static HodirState const none{};
    HodirState const* state = bot->GetInstanceId() ? hodirStates.Find(bot->GetInstanceId()) : nullptr;
    return state ? *state : none;
}

HodirMine& Mine(Player* bot) { return hodirStates.For(bot->GetInstanceId()).mine[bot->GetGUID()]; }
}
