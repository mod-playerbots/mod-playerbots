/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONPREDICT_H
#define PLAYERBOTS_ULDALGALONPREDICT_H

#include "AlgalonState.h"

namespace UldAlgalon
{
void AlgalonTickPrediction(AlgalonEncounterState& state, Player* bot);
bool IsAlgalonHealAheadDue(Player* bot);
bool HealAheadOfHit(Player* bot);
bool IsAlgalonSpikeHealDue(Player* bot);
bool AnswerSpike(Player* bot);
}

#endif
