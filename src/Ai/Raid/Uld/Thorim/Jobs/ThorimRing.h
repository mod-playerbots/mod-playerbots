/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMRING_H
#define PLAYERBOTS_ULDTHORIMRING_H

#include "ThorimCommon.h"

namespace UldThorim
{
struct ThorimEncounterState;
void UpdateThorimRing(ThorimEncounterState& state, Player* bot);
void ThorimTickChainLightning(ThorimEncounterState& state, Player* bot);
uint8 const* MeleeSlotOf(Player* bot);
Spot ThorimRingSpot(Player* bot, Unit* boss);
bool ThorimRingWantsMove(Player* bot, Position const& spot);
bool ThorimMeleeRingSettled(Player* bot);
bool ThorimRingMeleeOnFloor(Player* bot);
bool ThorimRingBlizzardCovered(Player* bot, Position const& ringPoint);
Spot ThorimRingBlizzardStep(Player* bot);
bool ThorimRingSteppedOut(Player* bot);
bool ThorimRingChainWait(Player* bot, Position const& destination);
bool ThorimRingWaitingOnChain(Player* bot);
bool ThorimKillingSpreeHeld(Player* bot);
}

#endif
