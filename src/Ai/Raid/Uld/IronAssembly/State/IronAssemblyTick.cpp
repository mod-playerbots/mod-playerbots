/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyBattleRez.h"
#include "IronAssemblyLastRune.h"
#include "IronAssemblyMeltdown.h"
#include "IronAssemblyNature.h"
#include "IronAssemblyPunch.h"
#include "IronAssemblyRebuff.h"
#include "IronAssemblyStands.h"
#include "IronAssemblyStateWrite.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include <algorithm>

namespace UldIronAssembly
{
void TickIronAssembly(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID || !bot->GetInstanceId())
        return;

    ForgetView(bot);
    if (!InHall(bot))
        return;

    IronAssemblyEncounterState& state = ironAssemblyStates.For(bot->GetInstanceId());
    uint32 const now = std::max<uint32>(getMSTime(), 1);
    state.refreshMs = now;

    CouncilView const& view = ViewOf(bot);
    if (!view.active)
        return;

    if (!state.engagedAtMs && view.members.AliveCount() == 3)
        state.engagedAtMs = now;

    UpdateLastRune(state, bot);
    TickPrediction(state, bot);

    if (bot->getClass() == CLASS_SHAMAN)
        ElectNatureTotem(state, bot);

    if (view.ranged)
    {
        state.stackShiftHeading = StackOf(bot).heading;
        if (view.empowered)
            EnsureSpreadSlot(state, bot);
    }

    if (view.tank)
        UpdateMeltdownRunner(state, bot);
    else if (bot->getClass() == CLASS_DRUID)
        UpdateRez(state, bot);

    UpdateTankRises(state, bot);
}
}
