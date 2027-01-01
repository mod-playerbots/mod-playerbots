/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleState.h"
#include "Player.h"
#include "Playerbots.h"
#include "RazorscaleStateWrite.h"
#include "UldData.h"
#include "UldEncounterGate.h"

namespace UldRazorscale
{
namespace
{
constexpr std::time_t MAIN_TANK_PICK_COOLDOWN = 10;
}

RaidInstanceState<RazorscaleState> razorscaleStates;

bool MayPickMainTank(Player* bot)
{
    if (bot->GetMapId() != ULDUAR_MAP_ID || !BossStateGateLive(GET_PLAYERBOT_AI(bot), ULD_BOSS_RAZORSCALE))
        return true;

    RazorscaleState const* state = razorscaleStates.Find(bot->GetInstanceId());
    if (!state)
        return true;

    auto const last = state->lastPick.find(bot->GetGUID());
    return last == state->lastPick.end() || std::time(nullptr) - last->second >= MAIN_TANK_PICK_COOLDOWN;
}

void NoteMainTankPick(Player* bot)
{
    razorscaleStates.For(bot->GetInstanceId()).lastPick[bot->GetGUID()] = std::time(nullptr);
}
}
