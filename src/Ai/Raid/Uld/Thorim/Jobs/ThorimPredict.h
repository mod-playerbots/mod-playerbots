/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMPREDICT_H
#define PLAYERBOTS_ULDTHORIMPREDICT_H

#include "ThorimCommon.h"

namespace UldThorim
{
struct ThorimEncounterState;

void ThorimTickPrediction(ThorimEncounterState& state, Player* bot);
bool ThorimHealAheadDue(Player* bot);
bool CastThorimHealAhead(Player* bot);
bool ThorimSpikeHealDue(Player* bot);
bool CastThorimSpikeHeal(Player* bot);
}

#endif
