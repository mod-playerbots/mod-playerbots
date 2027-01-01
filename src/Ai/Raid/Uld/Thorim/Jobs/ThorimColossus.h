/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMCOLOSSUS_H
#define PLAYERBOTS_ULDTHORIMCOLOSSUS_H

#include "ThorimCommon.h"

namespace UldThorim
{
struct ThorimEncounterState;

void TickRunicSmash(ThorimEncounterState& state, Player* bot);
void ThorimTickRunicSmashCastBreaks(ThorimEncounterState& state, Player* bot);
void ThorimTickBarrierBail(ThorimEncounterState& state, Player* bot);

std::optional<bool> ThorimSafeLane(Player* bot);
bool ThorimRunicSmashImminent(Player* bot);
bool ThorimRunicSmashArmed(Player* bot);
std::optional<uint8> ThorimRunicSmashDodgeIndex(Player* bot);
bool ThorimRunicSmashSpotClear(Player* bot, float x);
Position ThorimSmashWaypoint(Player* bot, uint8 index);
bool ThorimRunicSmashReachHeld(Player* bot);
Spot ThorimSmashLineWalk(Player* bot);
bool ThorimBarrierBailLatched(Player* bot);
bool IsThorimBarrierBailDue(Player* bot);

bool DodgeRunicSmash(RaidWalkAction& self, Player* bot);
bool WalkAlongSmashLine(RaidWalkAction& self, Player* bot);
RowAction BailFromRunicBarrier();
}

#endif
