/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NorthrendBeastsState.h"

#include "Map.h"
#include "NorthrendBeastsStateWrite.h"
#include "Player.h"
#include "PlayerbotAI.h"

namespace ToCNorthrendBeasts
{
RaidInstanceState<BeastsState> beastsStates;

BeastsState const* BeastsStateOf(PlayerbotAI* botAI, Map*& map)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    map = bot ? bot->FindMap() : nullptr;
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId() || !bot->GetInstanceScript())
        return nullptr;

    BeastsState const* state = beastsStates.Find(bot->GetInstanceId());
    return state && FreshStamp(state->memoValid, state->memoMs) ? state : nullptr;
}

Unit* GetEngagedBeast(PlayerbotAI* botAI, NorthrendBeast beast)
{
    Map* map = nullptr;
    BeastsState const* state = BeastsStateOf(botAI, map);
    return state ? ResolveEngaged(map, state->beasts[Index(beast)]) : nullptr;
}

uint32 GetBeastsStageMask(PlayerbotAI* botAI)
{
    Map* map = nullptr;
    BeastsState const* state = BeastsStateOf(botAI, map);
    return state ? state->stage : 0;
}
}
