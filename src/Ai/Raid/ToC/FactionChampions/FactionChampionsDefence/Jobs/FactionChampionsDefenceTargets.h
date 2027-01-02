/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCETARGETS_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSDEFENCETARGETS_H

#include "FactionChampionsDefenceState.h"

class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
void UpdatePhysicalLatch(FactionChampionsDefenceState& state, PlayerbotAI* botAI, Unit* killTarget);

Unit* FactionChampionsPhysicalSwitchTarget(PlayerbotAI* botAI);
}

#endif
