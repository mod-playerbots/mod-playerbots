/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMBLIZZARD_H
#define PLAYERBOTS_ULDTHORIMBLIZZARD_H

#include <utility>
#include <vector>

#include "Position.h"

class Player;

namespace UldThorim
{
struct ThorimEncounterState;

std::vector<Position> const& ScanThorimBlizzard(ThorimEncounterState& state, Player* bot);
std::vector<Position> const& ThorimBlizzardSpots(Player* bot);
float ThorimSegmentDistance2d(Position const& point, Position const& from, Position const& to);
std::vector<std::pair<Position, Position>> ThorimBlizzardPathAhead(Player* bot);
bool ThorimRingBlizzardAhead(Player* bot, Position const& spot);
bool ThorimSpotUnderBlizzard(Player* bot, Position const& spot);
bool ThorimWalkUnderBlizzard(Player* bot, Position const& from, Position const& to);
}

#endif
