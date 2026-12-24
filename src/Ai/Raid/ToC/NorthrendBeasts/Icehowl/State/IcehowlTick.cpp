/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IcehowlState.h"

#include "IcehowlBreath.h"
#include "IcehowlCharge.h"
#include "IcehowlStateWrite.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"

namespace ToCNorthrendBeasts
{
void TickIcehowlCharge(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Map* map = bot->FindMap();
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return;

    RefreshCharge(botAI, chargeStates.For(bot->GetInstanceId()));
}

void TickIcehowlBreath(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Map* map = bot->FindMap();
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId() || !bot->IsAlive())
        return;

    RefreshBreath(botAI, bot, map, breathStates.For(bot->GetInstanceId()));
}
}
