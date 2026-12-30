/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONOPENING_H
#define _PLAYERBOT_SARTHARIONOPENING_H

#include "Position.h"
#include "RaidGeometry.h"
#include <optional>

class Creature;
class PlayerbotAI;

namespace OsSartharion
{
inline constexpr float RAID_WAITING_BEARING = -60.0f * RaidRows::RAID_PI / 180.0f;

std::optional<Position> SartharionWaitingSpot(PlayerbotAI* botAI, Creature* boss);
}

#endif
