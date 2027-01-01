/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "Timer.h"
#include "UldEncounterGate.h"
#include "XT002Common.h"
#include "XT002Healing.h"
#include "XT002State.h"
#include "XT002StateWrite.h"

namespace UldXT002
{
void TickXT002(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID || !bot->GetInstanceId())
        return;

    ForgetView(bot);
    if (!BossStateGateLive(botAI, ULD_BOSS_XT002))
        return;

    XT002State& state = xt002States.For(bot->GetInstanceId());
    state.refreshMs = getMSTime();
    if (!ViewOf(bot).Carrying())
        MineOf(bot).parked = false;

    if (!PlayerbotAI::IsHeal(bot))
        return;

    UpdateBombHeals(state.bombHeal, bot);

    uint8 const classId = bot->getClass();
    if (classId == CLASS_PALADIN || classId == CLASS_SHAMAN || classId == CLASS_PRIEST)
        ElectBuffTank(state.buffTank, bot);
}
}
