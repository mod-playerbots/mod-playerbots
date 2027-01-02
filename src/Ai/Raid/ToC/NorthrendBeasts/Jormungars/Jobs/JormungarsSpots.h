/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJORMUNGARSSPOTS_H
#define PLAYERBOTS_TOCJORMUNGARSSPOTS_H

#include <vector>

#include "EncounterHelpers.h"
#include "JormungarsMoves.h"

namespace ToCNorthrendBeasts
{
constexpr float SWEEP_DISTANCE_STEP = 2.0f;
constexpr float SWEEP_ANGLE_STEP = static_cast<float>(M_PI) / 8.0f;

bool ClearOfCircles(std::vector<EncounterHelpers::HazardCircle> const& circles, Position const& spot);
bool FindWormSpot(Player* bot, WormMovePlan const& plan, Position& spot, WormSpotTier& tier);
}

#endif
