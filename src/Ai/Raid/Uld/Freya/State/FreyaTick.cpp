/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaArmy.h"
#include "FreyaBurn.h"
#include "FreyaHealing.h"
#include "FreyaStateWrite.h"
#include "PlayerbotAI.h"

namespace UldFreya
{
void TickFreya(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!bot || !bot->GetInstanceId())
        return;

    ForgetView(bot);
    if (!ViewOf(bot).freya)
        return;

    FreyaState& state = freyaStates.For(bot->GetInstanceId());
    UpdateBurn(state.burn, bot);

    if (IsTankHealer(bot))
        UpdateTankHeal(state.heal, bot);

    if (bot->getClass() == CLASS_DEATH_KNIGHT && !Lashers(bot).empty())
        UpdateGhoulMark(state.army, bot);
}
}
