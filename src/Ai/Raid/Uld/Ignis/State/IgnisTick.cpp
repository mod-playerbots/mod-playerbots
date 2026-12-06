/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisState.h"

#include "IgnisCommon.h"
#include "IgnisKite.h"
#include "IgnisStateWrite.h"
#include "IgnisTanks.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidEncounter.h"
#include "Timer.h"
#include "UldData.h"
#include "UldEncounterGate.h"
#include "Unit.h"

namespace UldIgnis
{
void TickIgnis(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID || !bot->GetInstanceId() ||
        !BossStateGateLive(botAI, ULD_BOSS_IGNIS))
        return;

    IgnisState& state = ignisStates.For(bot->GetInstanceId());
    state.refreshMs = getMSTime();

    Unit* boss = GetEngagedIgnis(botAI);
    if (!boss)
        return;

    if (boss->GetVictim() == bot && PlayerbotAI::IsMainTank(bot))
        UpdateIgnisTankArc(state.arc, boss);

    if (PlayerbotAI::IsTank(bot) && GetIgnisConstructTankIndex(bot) >= 0)
        ElectIgnisDrivenConstruct(state, botAI, bot);
}
}
