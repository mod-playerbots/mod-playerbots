/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JaraxxusState.h"

#include "Player.h"
#include "Timer.h"
#include "JaraxxusStateWrite.h"

using namespace TrialOfTheCrusaderHelpers;

namespace ToCJaraxxus
{
namespace
{
constexpr uint32 JARAXXUS_SCAN_STALE_MS = 1000;

JaraxxusState* FindState(Player* bot)
{
    if (!bot || !bot->IsInWorld() || bot->GetMapId() != TRIAL_OF_THE_CRUSADER_MAP_ID || !bot->GetInstanceId())
        return nullptr;

    return jaraxxusStates.Find(bot->GetInstanceId());
}
}

RaidInstanceState<JaraxxusState> jaraxxusStates;

JaraxxusState const* StateOf(Player* bot) { return FindState(bot); }

JaraxxusScan const* ScanFor(Player* bot)
{
    JaraxxusState const* state = StateOf(bot);
    if (!state || !state->scan.valid || getMSTimeDiff(state->scan.stampMs, getMSTime()) > JARAXXUS_SCAN_STALE_MS)
        return nullptr;

    return &state->scan;
}

JaraxxusMine* Mine(Player* self)
{
    JaraxxusState* state = FindState(self);
    return state ? &state->mine[self->GetGUID()] : nullptr;
}
}
