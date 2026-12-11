/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleState.h"

#include "Player.h"
#include "PlayerbotAI.h"
#include "RazorscaleStateWrite.h"
#include "UldData.h"
#include "UldEncounterGate.h"

namespace UldRazorscale
{
RaidInstanceState<RazorscaleInstanceState> razorscaleStates;

RazorscaleInstanceState const* RazorscaleStateOf(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != ULDUAR_MAP_ID || !BossStateGateLive(botAI, ULD_BOSS_RAZORSCALE))
        return nullptr;

    return razorscaleStates.Find(bot->GetInstanceId());
}

void NoteRazorscaleRoleSwap(Player* bot)
{
    ObjectGuid botGuid = bot->GetGUID();
    if (!botGuid)
        return;

    razorscaleStates.For(bot->GetInstanceId()).lastRoleSwapTime[botGuid] = std::time(nullptr);
}
}
