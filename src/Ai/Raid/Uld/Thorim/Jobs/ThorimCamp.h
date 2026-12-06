/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMCAMP_H
#define PLAYERBOTS_ULDTHORIMCAMP_H

#include "Define.h"
#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldThorim
{
struct ThorimEncounterState;

void EnsureRangedSlot(ThorimEncounterState& state, Player* bot);
void UpdateThorimCamp(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot);
bool RangedSlotOf(Player* bot, uint8& slot);
Position const& RangedSpot(uint8 slot);
bool ThorimRangedSpot(PlayerbotAI* botAI, Player* bot, Unit* boss, uint8 slot, Position& out, uint8& orbIndex,
                      bool& stepped, bool& exited, bool& waiting);

bool ThorimCampWalkBridgesChain(Player* bot, uint8 slot, Position const& shelter);
bool ThorimCampSpotInLitCone(PlayerbotAI* botAI, Position const& spot);
bool ThorimCampBlizzardEscape(PlayerbotAI* botAI, Player* bot, Position& out);
bool ThorimCampWaitingOnChain(PlayerbotAI* botAI, Player* bot);
void ThorimTickCampCastBreaks(ThorimEncounterState& state, PlayerbotAI* botAI);
}

#endif
