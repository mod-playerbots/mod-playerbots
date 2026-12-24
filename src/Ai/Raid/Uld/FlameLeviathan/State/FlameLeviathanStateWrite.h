/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANSTATEWRITE_H
#define PLAYERBOTS_ULDFLAMELEVIATHANSTATEWRITE_H

#include "FlameLeviathanState.h"
#include "RaidInstanceState.h"

namespace UldFlameLeviathan
{
extern RaidInstanceState<FlameLeviathanState> flStates;

FlameLeviathanState& FlameLeviathanStateFor(Player* bot);
}

#endif
