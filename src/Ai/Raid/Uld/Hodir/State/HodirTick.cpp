/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirCommon.h"
#include "HodirState.h"
#include "HodirStateWrite.h"
#include "HodirStorm.h"
#include "HodirTanks.h"
#include "HodirTargets.h"

namespace UldHodir
{
void TickHodirEncounter(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID || !bot->GetInstanceId())
        return;

    ForgetView(bot);
    HodirView const& view = ViewOf(bot);
    if (!view.hodir)
        return;

    HodirState& state = hodirStates.For(bot->GetInstanceId());
    LatchStormReceivers(state, bot);
    if (!view.engaged)
        return;

    if (!view.tank)
        PushStormRallyOutOfReach(state, bot);

    if (TankSeatOf(bot) != TankSeat::None)
        UpdateHold(state, bot);

    if (!view.heal && !view.tank)
    {
        AssignOpeningBlock(state, bot);
        RankBreakers(state, bot);
    }
}

void ResetHodirEncounter(PlayerbotAI* botAI) { hodirStates.Reset(botAI->GetBot()->GetInstanceId()); }
}
