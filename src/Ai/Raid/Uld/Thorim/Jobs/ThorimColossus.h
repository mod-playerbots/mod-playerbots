/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMCOLOSSUS_H
#define PLAYERBOTS_ULDTHORIMCOLOSSUS_H

#include "Position.h"
#include "ThorimCommon.h"

class Player;
class PlayerbotAI;

namespace UldThorim
{
struct ThorimEncounterState;

void TickRunicSmash(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot);
bool ThorimPreferredGauntletLane(PlayerbotAI* botAI, bool& useLeftLane);

bool ThorimRunicSmashImminent(PlayerbotAI* botAI);
bool ThorimRunicSmashArmed(PlayerbotAI* botAI, Player* bot);
void ThorimTickRunicSmashCastBreaks(ThorimEncounterState& state, PlayerbotAI* botAI);

void ThorimTickBarrierBail(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot);
bool ThorimBarrierBailLatched(PlayerbotAI* botAI, Player* bot);

bool IsThorimRunicSmashDodgeDue(PlayerbotAI* botAI, Player* bot);
bool ThorimRunicSmashSpotClear(PlayerbotAI* botAI, Player* bot, float x);
Position ThorimRunicSmashDodgeSpot(Player* bot, bool safeLane, uint8 index);
bool ThorimRunicSmashReachHeld(PlayerbotAI* botAI, Player* bot);
bool IsThorimBarrierBailDue(PlayerbotAI* botAI, Player* bot);
}

#endif
