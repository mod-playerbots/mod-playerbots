/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002HAZARDS_H
#define PLAYERBOTS_ULDXT002HAZARDS_H

#include "XT002Common.h"

namespace UldXT002
{
using Berth = std::pair<Point, float>;

bool HazardDodgeDue(Player* bot);
bool InsideHazard(Player* bot);
bool BehindMeetsHazard(Player* bot);
bool DodgeHazards(RaidWalkAction& walker, Player* bot);
bool WalkClearOf(RaidWalkAction& walker, Player* bot, std::vector<Berth> const& berths);
}

#endif
