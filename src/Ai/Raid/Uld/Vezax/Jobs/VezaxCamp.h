/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXCAMP_H
#define PLAYERBOTS_ULDVEZAXCAMP_H

#include "Define.h"
#include "Position.h"

class Player;
class PlayerbotAI;

namespace UldVezax
{
struct VezaxEncounterState;

enum class VezaxFormation
{
    Outside,
    NoBoss,
    Idle,
    On,
    Kept
};

VezaxFormation ReadVezaxFormation(PlayerbotAI* botAI);
bool VezaxFormationActive(PlayerbotAI* botAI);

float VezaxSlotTolerance(Player* bot);
void EnsureVezaxSlotAssignments(VezaxEncounterState& state, Player* bot);
bool TryGetVezaxSlot(Player* bot, Position& position);

bool IsVezaxRaidPositionDue(PlayerbotAI* botAI, Player* bot);
void UpdateVezaxCamp(VezaxEncounterState& state, PlayerbotAI* botAI);
}

#endif
