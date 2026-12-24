/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRSHED_H
#define PLAYERBOTS_ULDHODIRSHED_H

#include "Define.h"
#include "Position.h"

class Player;
class PlayerbotAI;

namespace UldHodir
{
bool GetHodirStarlightZoneAt(PlayerbotAI* botAI, Player* bot, Position& out);

bool GetHodirShuttleLeg(PlayerbotAI* botAI, Player* bot, Position& out);

bool GetHodirShedHop(PlayerbotAI* botAI, Player* bot, Position& out, uint32& flightMs);

bool IsHodirShedHopInFlight(Player* bot);

bool IsHodirBitingColdShedArmed(PlayerbotAI* botAI, Player* bot);

bool IsHodirBitingColdUp(PlayerbotAI* botAI, Player* bot);
}

#endif
