/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSSTATEWRITE_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSSTATEWRITE_H

#include "FactionChampionsState.h"
#include "RaidInstanceState.h"

namespace ToCFactionChampionsFight
{
extern RaidInstanceState<FactionChampionsState> championStates;
extern RaidInstanceState<GripChainState> chainStates;

FactionChampionsState* StateFor(Player* bot);
GripChainState* ChainFor(Player* bot);
}

#endif
