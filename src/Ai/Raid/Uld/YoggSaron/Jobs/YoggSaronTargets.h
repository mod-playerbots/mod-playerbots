/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONTARGETS_H
#define PLAYERBOTS_YOGGSARONTARGETS_H

#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
Unit* YoggSaronGazeSideTarget(Player* bot);

bool TargetPriorityDue(Player* bot);
bool SetTargetPriority(YoggSaronFighter& hands, Player* bot);
}

#endif
