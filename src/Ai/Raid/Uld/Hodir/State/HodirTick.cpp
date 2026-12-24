/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirState.h"

#include "Player.h"
#include "PlayerbotAI.h"
#include "UldData.h"
#include "HodirCommon.h"
#include "HodirStateWrite.h"
#include "HodirStorm.h"
#include "HodirTanks.h"
#include "HodirTargets.h"
#include "HodirThreat.h"
#include "UldTargets.h"

namespace UldHodir
{
void TickHodirEncounter(PlayerbotAI* botAI)
{
    UldTargetReadScope const share(botAI);
    Player* bot = botAI->GetBot();
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID || !bot->GetInstanceId() || !GetHodir(botAI))
        return;

    HodirState& state = hodirStates.For(bot->GetInstanceId());
    LatchHodirStormReceivers(state, bot);
    if (!PlayerbotAI::IsTank(bot))
        SeedHodirStormRally(state, bot, bot);

    if (!IsHodirEngaged(botAI))
        return;

    if (!PlayerbotAI::IsTank(bot))
        PushHodirStormRallyOutOfReach(state, botAI, bot);

    if (PlayerbotAI::IsMainTank(bot) || PlayerbotAI::IsAssistTankOfIndex(bot, 0, true))
        UpdateHodirHold(state, botAI, bot);

    if (!PlayerbotAI::IsHeal(bot) && !PlayerbotAI::IsTank(bot))
        RankHodirBreakers(state, botAI, bot);
}

void ResetHodirEncounter(PlayerbotAI* botAI) { hodirStates.Reset(botAI->GetBot()->GetInstanceId()); }
}
