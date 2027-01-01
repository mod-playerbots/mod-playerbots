/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONGAZE_H
#define PLAYERBOTS_YOGGSARONGAZE_H

#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

void YoggSaronTickGazeClock(YoggSaronEncounterState& state, Player* bot);
bool YoggSaronGazeActive(Player* bot);
bool YoggSaronTurnsEarly(Player* bot);
bool YoggSaronTurnedFromGaze(Player* bot);
bool YoggSaronOutsideGaze(Player* bot, Unit* yogg, Unit* target);

bool GazeDue(Player* bot);
bool TurnFromGaze(YoggSaronFighter& legs, Player* bot);
}

#endif
