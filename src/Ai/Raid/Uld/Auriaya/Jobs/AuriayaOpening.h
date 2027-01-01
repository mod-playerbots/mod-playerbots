/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDAURIAYAOPENING_H
#define PLAYERBOTS_ULDAURIAYAOPENING_H

#include "Position.h"
#include <optional>

class Creature;
class PlayerbotAI;

namespace UldAuriaya
{
std::optional<Position> AuriayaWaitingSpot(PlayerbotAI* botAI, Creature* auriaya);
}

#endif
