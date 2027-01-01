/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONPREDICT_H
#define PLAYERBOTS_YOGGSARONPREDICT_H

#include "YoggSaronCommon.h"

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

void YoggSaronTickPrediction(YoggSaronEncounterState& state, Player* bot);

bool SpikeHealDue(Player* bot);
bool CastSpikeHeal(Player* bot);
bool HealAheadDue(Player* bot);
bool CastHealAhead(Player* bot);
bool HealerEngineDue(Player* bot);
bool EnterCombatEngine(Player* bot);
}

#endif
