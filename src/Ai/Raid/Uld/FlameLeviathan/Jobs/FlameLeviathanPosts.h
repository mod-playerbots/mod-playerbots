/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANPOSTS_H
#define PLAYERBOTS_ULDFLAMELEVIATHANPOSTS_H

#include "FlameLeviathanState.h"

namespace UldFlameLeviathan
{
void OrderFlameLeviathanSiegeEngines(FlameLeviathanState& state, Player* bot, Unit* boss);
int8 FlameLeviathanCornerPost(PlayerbotAI* botAI, Player* bot);
int8 FlameLeviathanHullCornerPost(PlayerbotAI* botAI, Player* bot, Unit* hull);
}

#endif
