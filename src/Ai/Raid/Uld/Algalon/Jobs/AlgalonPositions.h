/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONPOSITIONS_H
#define PLAYERBOTS_ULDALGALONPOSITIONS_H

#include "AlgalonState.h"

class Creature;
class Group;
class Player;
class PlayerbotAI;

namespace UldAlgalon
{
void ReleaseMelee(Creature* boss, AlgalonEncounterState& state, uint32 now);
void EnsureAlgalonSlotAssignments(Player* bot, AlgalonEncounterState& state);
bool IsAlgalonRaidPositionDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonRebirthFormDue(PlayerbotAI* botAI, Player* bot);

bool AlgalonHeadsForFarHole(Player* bot);
bool AlgalonTakesRingSlot(Player* bot);
bool AlgalonMeleeStaged(Player* bot);
bool TryGetAlgalonSlotPosition(uint8 slotIndex, Position& position);
bool TryGetAlgalonSlot(Player* bot, Position& position, bool* waypoint = nullptr);
bool GetAlgalonSlotAnchor(Player* bot, Position& slot);
bool GetAlgalonDodgeAnchor(Player* bot, Position& anchor);
}

#endif
