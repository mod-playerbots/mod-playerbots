/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RitualSummonTriggers.h"

#include "Playerbots.h"
#include "RitualStateValue.h"
#include "RitualSummonActions.h"

namespace
{
constexpr time_t SEARCH_SECONDS = 2;
}

bool RitualChannelTrigger::IsActive() { return AI_VALUE(RitualState&, "ritual state").ChannelSpell != 0; }

bool RitualStoneTrigger::IsActive()
{
    RitualState& state = AI_VALUE(RitualState&, "ritual state");
    return state.Stone && !state.ChannelSpell;
}

bool RitualPortalTrigger::IsActive()
{
    RitualState& state = AI_VALUE(RitualState&, "ritual state");
    if (state.Stone || state.ChannelSpell)
        return _found = false;

    // Walking to a known portal: nothing to look up.
    if (!state.Portal.IsEmpty())
        return true;

    // Search every few seconds, but check on each tick between a find and the walk starting.
    time_t const now = time(nullptr);
    if (!_found && now < _nextSearch)
        return false;

    _nextSearch = now + SEARCH_SECONDS;
    return _found = FindRitualPortalToJoin(botAI) != nullptr;
}
