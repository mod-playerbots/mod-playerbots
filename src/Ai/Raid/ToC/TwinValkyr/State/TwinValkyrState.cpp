/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TwinValkyrState.h"

#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "TwinValkyrStateWrite.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCTwinValkyr
{
namespace
{
constexpr uint32 TWIN_STATE_STALE_MS = 1000;

TwinValkyrState* FindState(Player* bot)
{
    Map* map = bot ? bot->FindMap() : nullptr;
    if (!map || map->GetId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId() || !bot->GetInstanceScript())
        return nullptr;

    return twinStates.Find(bot->GetInstanceId());
}
}

RaidInstanceState<TwinValkyrState> twinStates;

TwinValkyrState const* StateOf(PlayerbotAI* botAI)
{
    TwinValkyrState const* state = FindState(botAI ? botAI->GetBot() : nullptr);
    if (!state || !state->memoValid || getMSTimeDiff(state->memoMs, getMSTime()) > TWIN_STATE_STALE_MS)
        return nullptr;

    return state;
}

TwinValkyrMine* Mine(Player* self)
{
    TwinValkyrState* state = FindState(self);
    return state ? &state->mine[self->GetGUID()] : nullptr;
}
}
