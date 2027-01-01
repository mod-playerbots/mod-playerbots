/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRSTANDS_H
#define PLAYERBOTS_ULDHODIRSTANDS_H

#include "HodirWalk.h"

namespace UldHodir
{
std::optional<Position> DodgePreference(Player* bot);
std::vector<HazardCircle> StandHazards(Player* bot, bool casters, float declump, IcicleBerth berth);
bool StandWalkDue(Player* bot);
bool WalkToStand(RaidWalkAction& act, Player* bot);
}

#endif
