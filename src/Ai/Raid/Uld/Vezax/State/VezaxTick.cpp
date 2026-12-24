/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "VezaxState.h"

#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "VezaxCamp.h"
#include "VezaxStateWrite.h"

namespace UldVezax
{
void TickVezax(PlayerbotAI* botAI)
{
    if (VezaxEncounterActive(botAI))
    {
        VezaxEncounterState& state = vezaxEncounterStates.For(botAI->GetBot()->GetInstanceId());
        if (!state.engageMs)
            state.engageMs = getMSTime();

        UpdateVezaxCamp(state, botAI);
    }
}
}
