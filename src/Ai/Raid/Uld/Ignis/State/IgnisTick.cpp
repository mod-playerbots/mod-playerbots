/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Creature.h"
#include "IgnisKite.h"
#include "IgnisState.h"
#include "IgnisStateWrite.h"
#include "IgnisTanks.h"
#include "Timer.h"
#include "UldEncounterGate.h"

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

    if (!Engaged(bot))
        return;

    Creature* boss = ViewOf(bot).boss;
    if (boss->GetVictim() == bot && PlayerbotAI::IsMainTank(bot))
        StepArc(state.arc, boss);

    if (ConstructTankIndex(bot) >= 0)
        ElectConstruct(state, bot);
}
}
