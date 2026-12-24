/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsBallState.h"

#include <vector>

#include "FactionChampionsBallCommon.h"
#include "FactionChampionsBallCyclone.h"
#include "FactionChampionsBallKite.h"
#include "FactionChampionsBallOpener.h"
#include "FactionChampionsBallStateWrite.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "ToCEncounterGate.h"

namespace ToCFactionChampionsFight
{
namespace
{
BallState* RefreshBall(PlayerbotAI* botAI)
{
    if (!botAI || !ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    Player* bot = botAI->GetBot();
    if (!bot->GetInstanceId())
        return nullptr;

    BallState& state = ballStates.For(bot->GetInstanceId());
    uint32 const now = getMSTime();
    if (state.memoValid && state.memoMs == now)
        return &state;

    state.memoMs = now;
    state.memoValid = true;

    std::vector<Player*> const members = GroupOnMap(bot);
    UpdateOpener(state, botAI, members);
    UpdateCycloneStands(state, botAI, members);
    BreakChasedCasts(state, botAI, members, now);
    return &state;
}
}

void TickFactionChampionsBall(PlayerbotAI* botAI) { RefreshBall(botAI); }
}
