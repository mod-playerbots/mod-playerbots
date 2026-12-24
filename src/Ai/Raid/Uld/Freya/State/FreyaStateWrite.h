/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYASTATEWRITE_H
#define PLAYERBOTS_ULDFREYASTATEWRITE_H

#include "FreyaState.h"
#include "RaidInstanceState.h"

namespace UldFreya
{
extern RaidInstanceState<FreyaArmyState> freyaArmyStates;
extern RaidInstanceState<FreyaTankHealState> freyaTankHealStates;
}

#endif
