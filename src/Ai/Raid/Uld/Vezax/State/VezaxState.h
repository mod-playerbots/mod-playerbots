/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXSTATE_H
#define PLAYERBOTS_ULDVEZAXSTATE_H

#include "EncounterHelpers.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <unordered_map>

class Creature;
class Player;
class PlayerbotAI;
class Unit;

namespace UldVezax
{
struct VezaxMine
{
    bool inSlot = false;
};

struct VezaxState
{
    std::unordered_map<ObjectGuid, uint8> slotAssignments;
    GuidUnorderedSet formationJoined;
    std::unordered_map<ObjectGuid, VezaxMine> mine;

    Position crashImpact;
    uint32 crashCastMs = 0;
    uint32 crashWindowMs = 0;
    ObjectGuid crashMarked;

    bool vaporKilled = false;
    bool animusSummoned = false;
    uint32 animusSummonMs = 0;
    ObjectGuid animus;
    EncounterHelpers::BurstHoldState animusHold;
    bool animusJoined = false;
    uint32 engageMs = 0;
    uint32 vaporSummonMs = 0;
    uint8 vaporSummons = 0;
    uint8 animusSurges = 0;
};

VezaxState const& StateOf(Player* bot);
VezaxMine& Mine(Player* bot);
void TickVezax(PlayerbotAI* botAI);
std::optional<Position> VezaxWaitingSpot(PlayerbotAI* botAI, Creature* vezax);
void ResetVezax(PlayerbotAI* botAI);

void Hush(Creature* pet);
void Unhush(Creature* pet);
bool IsHushed(Creature* pet);

void VezaxNoteShadowCrash(Unit* vezax, Position const& impact, uint32 flightMs);
void VezaxNoteVaporKilled(Unit* vapor);
void VezaxNoteAnimusSummoned(Unit* vapor);
void VezaxNoteVaporSummon(Unit* vezax);
void VezaxNoteSurge(Unit* vezax);
}

#endif
