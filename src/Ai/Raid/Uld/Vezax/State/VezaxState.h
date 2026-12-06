/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXSTATE_H
#define PLAYERBOTS_ULDVEZAXSTATE_H

#include "ObjectGuid.h"
#include "Position.h"
#include "VezaxCommon.h"

class Creature;
class Player;
class PlayerbotAI;
class Unit;

namespace UldVezax
{
struct VezaxEncounterState
{
    std::unordered_map<ObjectGuid, uint8> slotAssignments;
    GuidUnorderedSet formationJoined;

    Position crashImpact;
    uint32 crashCastMs = 0;
    uint32 crashWindowMs = 0;
    ObjectGuid crashMarked;

    bool vaporKilled = false;
    bool animusSummoned = false;
    uint32 animusSummonMs = 0;
    uint32 engageMs = 0;
    uint32 vaporSummonMs = 0;
    uint8 vaporSummons = 0;
    uint8 animusSurges = 0;
};

VezaxEncounterState const* VezaxStateOf(PlayerbotAI* botAI);

void TickVezax(PlayerbotAI* botAI);

void VezaxNoteShadowCrash(Unit* vezax, Position const& impact, uint32 flightMs);
void VezaxHushPet(Creature* pet);
void VezaxUnhushPet(Creature* pet);
bool VezaxIsHushedPet(Creature* pet);
void VezaxNoteVaporKilled(Unit* vapor);
void VezaxNoteAnimusSummoned(Unit* vapor);
void VezaxNoteVaporSummon(Unit* vezax);
void VezaxNoteSurge(Unit* vezax);

void ResetVezaxEncounter(PlayerbotAI* botAI);
}

#endif
