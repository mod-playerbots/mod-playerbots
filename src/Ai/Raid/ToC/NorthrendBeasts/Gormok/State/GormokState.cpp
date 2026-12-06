/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "GormokState.h"

#include "GormokStateWrite.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"

namespace ToCNorthrendBeasts
{
RaidInstanceState<FireBombCache> fireBombCaches;

RaidInstanceState<ImpaleResetState> impaleResets;

FireBombCache const* FireBombsOf(PlayerbotAI* botAI, Map*& map)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    map = bot ? bot->FindMap() : nullptr;
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return nullptr;

    FireBombCache const* cache = fireBombCaches.Find(bot->GetInstanceId());
    return cache && FreshStamp(cache->read, cache->readMs) ? cache : nullptr;
}

ImpaleResetState const* ImpaleResetOf(PlayerbotAI* botAI, Map*& map)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    map = bot ? bot->FindMap() : nullptr;
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return nullptr;

    ImpaleResetState const* state = impaleResets.Find(bot->GetInstanceId());
    return state && FreshStamp(state->memoValid, state->memoMs) ? state : nullptr;
}
}
