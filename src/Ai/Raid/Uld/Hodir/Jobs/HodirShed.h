/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDHODIRSHED_H
#define PLAYERBOTS_ULDHODIRSHED_H

#include "HodirWalk.h"

namespace UldHodir
{
bool BitingColdUp(Player* bot);
bool BitingColdShedArmed(Player* bot);
void CutShedHop(Player* bot);
bool ShedBitingCold(RaidWalkAction& act, Player* bot);
}

#endif
