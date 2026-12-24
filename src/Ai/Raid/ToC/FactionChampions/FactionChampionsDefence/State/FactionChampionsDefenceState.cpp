/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FactionChampionsDefenceState.h"

#include "FactionChampionsDefenceStateWrite.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "ToCEncounterGate.h"

namespace ToCFactionChampionsFight
{
namespace
{
constexpr uint32 DEFENCE_STALE_MS = 1000;

FactionChampionsDefenceState* FindDefence(Player* bot)
{
    return bot && bot->GetInstanceId() ? defenceStates.Find(bot->GetInstanceId()) : nullptr;
}
}

RaidInstanceState<FactionChampionsDefenceState> defenceStates;

FactionChampionsDefenceState const* DefenceOf(PlayerbotAI* botAI)
{
    if (!ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return nullptr;

    FactionChampionsDefenceState const* state = FindDefence(botAI->GetBot());
    if (!state || !state->memoValid || getMSTimeDiff(state->memoMs, getMSTime()) > DEFENCE_STALE_MS)
        return nullptr;

    return state;
}

FactionChampionsDefenceMine* DefenceMineFor(Player* self)
{
    FactionChampionsDefenceState* state = FindDefence(self);
    return state ? &state->mine[self->GetGUID()] : nullptr;
}

void FactionChampionsTrackWallGrip(PlayerbotAI* botAI, Unit* champion)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!champion || !bot || !bot->GetInstanceId() || !ToCEncounterIsLive(botAI, ToCEncounter::FactionChampions))
        return;

    FactionChampionsDefenceState& state = defenceStates.For(bot->GetInstanceId());
    auto const duty = state.walls.find(bot->GetGUID());
    if (duty == state.walls.end() || duty->second.champion != champion->GetGUID() || duty->second.gripped)
        return;

    duty->second.gripped = true;
    duty->second.grippedMs = getMSTime();
}
}
