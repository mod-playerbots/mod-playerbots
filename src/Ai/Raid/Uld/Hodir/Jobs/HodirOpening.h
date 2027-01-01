/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIROPENING_H
#define PLAYERBOTS_ULDHODIROPENING_H

#include "Position.h"
#include <optional>

class Creature;
class PlayerbotAI;

namespace UldHodir
{
std::optional<Position> HodirWaitingSpot(PlayerbotAI* botAI, Creature* hodir);
}

#endif
