/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONSCAN_H
#define PLAYERBOTS_ULDALGALONSCAN_H

#include "AlgalonState.h"

class Creature;
class Player;

namespace UldAlgalon
{
void ScanRoom(Creature* boss, AlgalonEncounterState& state, uint32 now);
AlgalonPhase ReadPhase(Creature* boss, AlgalonEncounterState const& state);
}

#endif
