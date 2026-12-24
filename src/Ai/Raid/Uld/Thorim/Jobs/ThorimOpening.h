/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMOPENING_H
#define PLAYERBOTS_ULDTHORIMOPENING_H

#include "Define.h"
#include "Position.h"

class Player;
class PlayerbotAI;

namespace UldThorim
{
bool ThorimPhase2ElapsedMs(PlayerbotAI* botAI, uint32& elapsedMs);
bool ThorimPhase2OpeningHold(PlayerbotAI* botAI, Player* bot, Position const& holdSpot);
bool ThorimBalconyHoldSpot(PlayerbotAI* botAI, Player* bot, Position& out);
bool ThorimOpeningSpot(PlayerbotAI* botAI, Player* bot, Position& out);
bool ThorimLustHeld(PlayerbotAI* botAI);

struct ThorimEncounterState;
void UpdateThorimOpening(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot);
}

#endif
