/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANKITE_H
#define PLAYERBOTS_ULDFLAMELEVIATHANKITE_H

#include <vector>

#include "FlameLeviathanCommon.h"

namespace UldFlameLeviathan
{
std::vector<Position> const& FlameLeviathanKiteRing();
Position PointToward(Position const& from, Position const& to, float maxDist);
int32 KiteAwayNode(Unit* vehicle, Unit* boss, std::vector<Position> const& ring, std::vector<Unit*> const* fires,
                   float margin);
}

#endif
