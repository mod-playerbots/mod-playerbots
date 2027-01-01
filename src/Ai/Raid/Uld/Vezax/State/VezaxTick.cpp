/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "VezaxAnimus.h"
#include "VezaxCamp.h"
#include "VezaxCommon.h"
#include "VezaxHolds.h"
#include "VezaxState.h"
#include "VezaxStateWrite.h"

namespace UldVezax
{
std::optional<Position> VezaxWaitingSpot(PlayerbotAI* botAI, Creature* vezax)
{
    Player* bot = botAI->GetBot();
    if (!TakesSlot(bot))
        return std::nullopt;

    // SlotOf only answers during the fight, read the slots themselves here
    VezaxState& state = vezaxStates.For(bot->GetInstanceId());
    auto slot = state.slotAssignments.find(bot->GetGUID());
    if (slot == state.slotAssignments.end())
    {
        AssignSlots(state, bot);
        slot = state.slotAssignments.find(bot->GetGUID());
    }

    return slot != state.slotAssignments.end() ? std::optional(SlotSpot(vezax, slot->second)) : std::nullopt;
}

void TickVezax(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    ForgetView(bot);
    if (ViewOf(bot).engaged)
    {
        VezaxState& state = vezaxStates.For(bot->GetInstanceId());
        if (!state.engageMs)
            state.engageMs = getMSTime();

        JoinCamp(state, bot);
        UpdateAnimusLead(state, bot);
    }
}
}
