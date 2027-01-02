/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCANUBARAKPHASES_H
#define PLAYERBOTS_TOCANUBARAKPHASES_H

#include "AnubarakCommon.h"

namespace ToCAnubarak
{
AnubarakPhase GetAnubarakPhase(PlayerbotAI* botAI);
bool AnubarakLeechingSwarmActive(PlayerbotAI* botAI);
bool AnubarakSwarmHealing(PlayerbotAI* botAI);
bool AnubarakBurstHeld(PlayerbotAI* botAI);
bool AnubarakLustOpen(PlayerbotAI* botAI);

int32 AnubarakMsUntilWave(AnubarakState const& state, uint32 now);
bool AnubarakWaveImminent(PlayerbotAI* botAI);

bool AnubarakChamberTriggerDue(PlayerbotAI* botAI);
bool SendAnubarakChamberTrigger(PlayerbotAI* botAI);
}

#endif
