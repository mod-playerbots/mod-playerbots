/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONPOSITIONS_H
#define PLAYERBOTS_ULDALGALONPOSITIONS_H

#include "AlgalonState.h"

namespace UldAlgalon
{
void ReleaseMelee(Creature* boss, AlgalonEncounterState& state, uint32 now);
void EnsureAlgalonSlotAssignments(Player* bot, AlgalonEncounterState& state);
bool AlgalonHeadsForFarHole(Player* bot);
bool AlgalonMeleeStaged(Player* bot);
bool AlgalonFormationHolds(Player* bot);
bool AlgalonWalkEndsInReach(Player* bot);
std::optional<Position> GetAlgalonSlotAnchor(Player* bot);
std::optional<Position> GetAlgalonDodgeAnchor(Player* bot);
bool IsAlgalonRaidPositionDue(Player* bot);
bool HoldSlot(RaidWalkAction& self, Player* bot, bool& reached);
}

#endif
