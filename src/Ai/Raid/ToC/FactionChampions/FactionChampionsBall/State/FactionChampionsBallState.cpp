/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsBallState.h"

#include "FactionChampionsBallStateWrite.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "ToCEncounterGate.h"

namespace ToCFactionChampionsFight
{
namespace
{
constexpr uint32 BALL_STALE_MS = 1000;

BallState* FindBall(Player* bot)
{
    return bot && bot->GetInstanceId() ? ballStates.Find(bot->GetInstanceId()) : nullptr;
}
}

RaidInstanceState<BallState> ballStates;

BallState const* BallOf(PlayerbotAI* botAI)
{
    if (!botAI || !ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    BallState const* state = FindBall(botAI->GetBot());
    if (!state || !state->memoValid || getMSTimeDiff(state->memoMs, getMSTime()) > BALL_STALE_MS)
        return nullptr;

    return state;
}

BallMine* BallMineFor(Player* self)
{
    BallState* state = FindBall(self);
    return state ? &state->mine[self->GetGUID()] : nullptr;
}

BallMine const* BallMineOf(Player* self)
{
    BallState const* state = FindBall(self);
    if (!state)
        return nullptr;

    auto const mine = state->mine.find(self->GetGUID());
    return mine != state->mine.end() ? &mine->second : nullptr;
}
}
