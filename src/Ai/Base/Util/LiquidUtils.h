/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_LIQUIDUTILS_H
#define PLAYERBOTS_LIQUIDUTILS_H

#include "Common.h"
#include "Map.h"

class WorldObject;

namespace ai::liquid
{

// True for a liquid that causes damage to a player. Magma causes damage on contact (Player::HandleDrowning).
// Slime with a liquid spell causes damage to a player who swims in it (Unit::ProcessTerrainStatusUpdate).
bool IsHarmful(LiquidData const& liquid);

// The same test for a unit with the size of the reference, at the position (x, y, z).
bool IsHarmfulAt(WorldObject* reference, float x, float y, float z);

}  // namespace ai::liquid

#endif
