/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANKITE_H
#define PLAYERBOTS_ULDFLAMELEVIATHANKITE_H

#include "FlameLeviathanState.h"

namespace UldFlameLeviathan
{
Position const& KiteNode(int32 node);
int32 KiteAwayNode(Unit* hull, Unit* boss, std::vector<Unit*> const* fires = nullptr, float margin = 0.0f);
void TakeKiteNode(FlameLeviathanMine& mine, Unit* boss, int32 node);
void AdvanceKite(FlameLeviathanMine& mine, Unit* hull, Unit* boss);
}

#endif
