/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironState.h"

#include "EncounterHelpers.h"
#include "Map.h"
#include "MimironCore.h"
#include "MimironHandover.h"
#include "MimironHazards.h"
#include "MimironSpread.h"
#include "MimironStateWrite.h"
#include "MimironTargets.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidEncounter.h"
#include "Timer.h"
#include "UldData.h"
#include "UldEncounterGate.h"
#include "UldTargets.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
namespace
{
void TickMimironObs(MimironState& state, PlayerbotAI* botAI, Player* bot)
{
    MimironObsState& obs = state.obs;
    if (obs.scanMs && GetMSTimeDiffToNow(obs.scanMs) < ULDUAR_MIMIRON_OBS_SCAN_INTERVAL_MS)
        return;

    obs.scanMs = getMSTime();
    UpdateMimironSeedClock(state.handover, botAI, bot);

    Unit* leviathanMkII = GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII);
    Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001);
    Unit* aerialCommandUnit = GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT);

    if (!leviathanMkII && !vx001 && !aerialCommandUnit)
    {
        state.fight = MimironFightState();
        UpdateMimironHandover(state.handover, botAI, bot);
        return;
    }

    ResetMimironHandover(state.handover);
}

void TickMimironFight(MimironFightState& state, PlayerbotAI* botAI, Player* bot)
{
    LatchMimironCoreCarrier(state, bot);
    UpdateMimironFireBots(state, botAI, bot);
    UpdateMimironSpread(state, botAI, bot);
}
}

bool MimironTick(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID)
        return false;

    UldTargetReadScope const share(botAI);
    MimironState& state = mimironStates.For(bot->GetInstanceId());
    uint32 const lastScanMs = state.obs.scanMs;
    TickMimironObs(state, botAI, bot);

    if (BossStateGateLive(botAI, ULD_BOSS_MIMIRON))
        TickMimironFight(state.fight, botAI, bot);

    return state.obs.scanMs != lastScanMs;
}
}
