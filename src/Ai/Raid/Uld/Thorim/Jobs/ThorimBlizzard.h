/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMBLIZZARD_H
#define PLAYERBOTS_ULDTHORIMBLIZZARD_H

#include "ThorimCommon.h"
#include <utility>
#include <vector>

namespace UldThorim
{
struct ThorimEncounterState;
void ScanThorimBlizzard(ThorimEncounterState& state, Player* bot);
std::vector<HazardCircle> ThorimBlizzardCircles(Player* bot);
bool ThorimSlowedByBlizzard(Player const* bot);
float ThorimSegmentDistance2d(Position const& point, Position const& from, Position const& to);
std::vector<std::pair<Position, Position>> ThorimBlizzardPathAhead(Player* bot);
bool ThorimRingBlizzardAhead(Player* bot, Position const& spot);
bool ThorimSpotUnderBlizzard(Player* bot, Position const& spot);
bool ThorimWalkUnderBlizzard(Player* bot, Position const& from, Position const& to);
}

#endif
