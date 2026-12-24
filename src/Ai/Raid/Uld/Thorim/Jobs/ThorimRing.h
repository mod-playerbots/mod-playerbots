/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMRING_H
#define PLAYERBOTS_ULDTHORIMRING_H

#include "Define.h"
#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldThorim
{
struct ThorimEncounterState;

void EnsureMeleeSlot(ThorimEncounterState& state, Player* bot);
void UpdateThorimRing(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot);
bool MeleeSlotOf(Player* bot, uint8& slot);
bool RingPoint(Player* bot, Unit* boss, float bearing, Position& out);
float RingSlotBearing(Player* bot, Unit* boss, uint8 slot);
bool StaticMeleeSpot(Unit* boss, uint8 slot, Position& out);

bool ThorimRingWantsMove(PlayerbotAI* botAI, Player* bot, Position const& spot);
bool ThorimMeleeRingSettled(PlayerbotAI* botAI, Player* bot);
bool ThorimRingMeleeOnFloor(PlayerbotAI* botAI, Player* bot);
bool ThorimRingBlizzardCovered(Player* bot, Position const& ringPoint);
bool ThorimRingBlizzardStep(PlayerbotAI* botAI, Player* bot, Position& out);
bool ThorimRingSteppedOut(PlayerbotAI* botAI, Player* bot);
void ThorimTickChainLightning(ThorimEncounterState& state, PlayerbotAI* botAI);
bool ThorimRingChainWait(PlayerbotAI* botAI, Player* bot, Position const& destination);
bool ThorimRingWaitingOnChain(PlayerbotAI* botAI, Player* bot);
bool ThorimKillingSpreeHeld(PlayerbotAI* botAI, Player* bot);
}

#endif
