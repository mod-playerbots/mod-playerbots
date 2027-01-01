/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaState.h"
#include "FreyaStateWrite.h"
#include "Playerbots.h"
#include "RaidEncounter.h"
#include "Timer.h"
#include "UldEncounterGate.h"

namespace UldFreya
{
RaidInstanceState<FreyaState> freyaStates;

namespace
{
constexpr uint32 STALE_MS = 1000;

template <class Part>
Part const* Fresh(Player* bot, Part FreyaState::*part)
{
    if (!bot->GetInstanceId() || !BossStateGateLive(GET_PLAYERBOT_AI(bot), ULD_BOSS_FREYA))
        return nullptr;

    FreyaState const* state = freyaStates.Find(bot->GetInstanceId());
    uint32 const scanMs = state ? (state->*part).scanMs : 0;
    return scanMs && GetMSTimeDiffToNow(scanMs) <= STALE_MS ? &(state->*part) : nullptr;
}
}

FreyaArmyState const* ArmyStateOf(Player* bot) { return Fresh(bot, &FreyaState::army); }
FreyaTankHealState const* TankHealStateOf(Player* bot) { return Fresh(bot, &FreyaState::heal); }
FreyaBurnState const* BurnStateOf(Player* bot) { return Fresh(bot, &FreyaState::burn); }

FreyaScan& MemoryOf(Player* bot)
{
    AiObjectContext* context = GET_PLAYERBOT_AI(bot)->GetAiObjectContext();
    return *AI_VALUE(FreyaScan*, "freya scan");
}
}
