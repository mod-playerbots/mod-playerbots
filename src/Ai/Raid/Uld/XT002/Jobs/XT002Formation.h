/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDXT002FORMATION_H
#define PLAYERBOTS_ULDXT002FORMATION_H

#include "XT002Common.h"

namespace UldXT002
{
std::vector<Point> OtherSlots(Player* bot);
std::optional<Position> XT002WaitingSpot(PlayerbotAI* botAI, Creature* xt002);
bool HomeWalkDue(Player* bot);
bool StandWalkDue(Player* bot);
bool WalkToStand(RaidWalkAction& walker, Player* bot);
}

#endif
