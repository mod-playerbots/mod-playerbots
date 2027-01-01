/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONSPACING_H
#define PLAYERBOTS_YOGGSARONSPACING_H

#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
bool Phase1HazardNear(Player* bot);
bool DodgePhase1Hazards(YoggSaronWalker& legs, Player* bot);
bool Phase2HazardNear(Player* bot);
bool DodgePhase2Hazards(YoggSaronWalker& legs, Player* bot);
bool SkullsBehindTarget(Player* bot);
bool StepClearOfSkulls(YoggSaronWalker& legs, Player* bot);
}

#endif
