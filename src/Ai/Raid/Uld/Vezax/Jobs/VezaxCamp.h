/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXCAMP_H
#define PLAYERBOTS_ULDVEZAXCAMP_H

#include "VezaxCommon.h"

namespace UldVezax
{
struct VezaxState;

bool InFormation(Player* bot);
void JoinCamp(VezaxState& state, Player* bot);
bool TakesSlot(Player* member);
void AssignSlots(VezaxState& state, Player* bot);

std::optional<Position> CampSlot(Player* bot);
std::optional<uint8> SlotOf(Player* bot);
bool InRightBlock(uint8 slot);
Position SlotSpot(Unit* vezax, uint8 slot);
Position StrafeFrom(Position const& slot, float yards);
bool PullIntoAnimusReach(Player* bot, Unit* animus, Position& spot);
void PullSlotIntoAnimusReach(Player* bot, Position& slot);

bool CampWalkDue(Player* bot);
bool WalkToCamp(RaidWalkAction& walker, Player* bot);
}

#endif
