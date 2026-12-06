/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleState.h"

#include "Player.h"
#include "PlayerbotAI.h"
#include "RazorscaleCommon.h"
#include "Unit.h"

namespace UldRazorscale
{
void TickRazorscale(PlayerbotAI* botAI)
{
    if (botAI->GetBot()->GetMapId() != ULDUAR_MAP_ID)
        return;

    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return;

    RazorscaleBossHelper razorscaleHelper(botAI);
    razorscaleHelper.UpdateBossAI();
}
}
