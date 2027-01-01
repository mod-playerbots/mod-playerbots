/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAWAYS_H
#define PLAYERBOTS_ULDFREYAWAYS_H

#include "FreyaHazards.h"

namespace UldFreya
{
struct FreyaWay
{
    Position leg;
    Position end;
};

using Stands = std::vector<Position>;

Hazards WayPools(Player* bot, float range);
Stands RingRound(Position const& centre, Position const& from, float radius, int stands);
std::optional<FreyaWay> WayTo(Player* bot, Stands const& stands, Hazards const& pools);
bool WalkRound(RaidWalkAction& walk, Player* bot, FreyaHop& hop, Hazards const& pools,
               std::function<bool(Position const&)> const& stillGood,
               std::function<std::vector<Stands>()> const& choices);
}

#endif
