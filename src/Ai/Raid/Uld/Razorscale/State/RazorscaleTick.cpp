/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Group.h"
#include "RazorscaleState.h"
#include "RazorscaleTanks.h"
#include <algorithm>

namespace UldRazorscale
{
void TickRazorscale(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != ULDUAR_MAP_ID || !ViewOf(bot).boss || !bot->GetGroup())
        return;

    if (std::ranges::none_of(bot->GetGroup()->GetMemberSlots(),
                             [](Group::MemberSlot const& slot) { return slot.flags & MEMBER_FLAG_MAINTANK; }))
        PickMainTank(bot);
}
}
