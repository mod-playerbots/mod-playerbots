/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMFROSTAURA_H
#define PLAYERBOTS_ULDTHORIMFROSTAURA_H

#include "ThorimCommon.h"

class Player;
class PlayerbotAI;

namespace UldThorim
{
struct ThorimEncounterState;

void ThorimTickFrostAuraPaladin(ThorimEncounterState& state, PlayerbotAI* botAI);

bool IsThorimFrostAuraPaladin(Player const* bot);
}

#endif
