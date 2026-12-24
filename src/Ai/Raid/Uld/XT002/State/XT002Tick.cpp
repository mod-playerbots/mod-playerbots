/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002State.h"

#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidEncounter.h"
#include "Timer.h"
#include "UldData.h"
#include "UldEncounterGate.h"
#include "XT002Common.h"
#include "XT002Healing.h"
#include "XT002StateWrite.h"

namespace UldXT002
{
void TickXT002(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID || !bot->GetInstanceId() ||
        !BossStateGateLive(botAI, ULD_BOSS_XT002))
        return;

    XT002State& state = xt002States.For(bot->GetInstanceId());
    state.refreshMs = getMSTime();

    if (!PlayerbotAI::IsHeal(bot))
        return;

    UpdateXT002BombHeals(state.bombHeal, bot);

    uint8 const classId = bot->getClass();
    if (classId == CLASS_PALADIN || classId == CLASS_SHAMAN || classId == CLASS_PRIEST)
        ElectXT002BuffTank(state.buffTank, bot, GetXT002(botAI));
}
}
