/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GormokState.h"

#include "GormokBombs.h"
#include "GormokStateWrite.h"
#include "GormokTanks.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"

namespace ToCNorthrendBeasts
{
void TickGormok(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    Map* map = bot->FindMap();
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return;

    if (bot->IsAlive())
        ScanFireBombs(botAI, map, fireBombCaches.For(bot->GetInstanceId()));

    RefreshImpaleReset(botAI, map, impaleResets.For(bot->GetInstanceId()));
}
}
