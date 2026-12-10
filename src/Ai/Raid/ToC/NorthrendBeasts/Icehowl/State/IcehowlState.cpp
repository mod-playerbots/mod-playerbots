/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IcehowlState.h"

#include "IcehowlStateWrite.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"

namespace ToCNorthrendBeasts
{
RaidInstanceState<IcehowlChargeState> chargeStates;

RaidInstanceState<IcehowlBreathState> breathStates;

IcehowlChargeState const* ChargeStateOf(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    Map* map = bot ? bot->FindMap() : nullptr;
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return nullptr;

    IcehowlChargeState const* state = chargeStates.Find(bot->GetInstanceId());
    return state && FreshStamp(state->memoValid, state->memoMs) ? state : nullptr;
}

IcehowlBreathState const* BreathStateOf(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    Map* map = bot ? bot->FindMap() : nullptr;
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId() || !bot->IsAlive())
        return nullptr;

    IcehowlBreathState const* state = breathStates.Find(bot->GetInstanceId());
    return state && FreshStamp(state->memoValid, state->memoMs) ? state : nullptr;
}
}
