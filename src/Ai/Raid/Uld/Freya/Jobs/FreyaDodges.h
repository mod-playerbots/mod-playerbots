/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYADODGES_H
#define PLAYERBOTS_ULDFREYADODGES_H

#include "FreyaCommon.h"

namespace UldFreya
{
bool NearNatureBomb(Player* bot);
bool LeaveNatureBomb(RaidWalkAction& walk, Player* bot);
bool TankByNatureBomb(Player* bot);
bool DragOffNatureBomb(RaidWalkAction& walk, Player* bot);
bool InSunBeam(Player* bot);
bool LeaveSunBeam(RaidWalkAction& walk, Player* bot);
Unit* SunbeamToLeave(Player* bot);
bool LeaveSunbeamTarget(RaidWalkAction& walk, Player* bot);
}

#endif
