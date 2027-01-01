/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDVEZAXMARK_H
#define PLAYERBOTS_ULDVEZAXMARK_H

#include "VezaxCommon.h"

namespace UldVezax
{
std::optional<Position> MarkSpot(Player* bot);
bool TakesMarkAway(Player* bot);
std::optional<Position> OwnMarkSpot(Player* bot);
bool MarkWalkDue(Player* bot);
bool WalkToMarkSpot(RaidWalkAction& walker, Player* bot);

Player* MarkedAllyClose(Player* bot);
bool LeaveMarkedAlly(RaidWalkAction& walker, Player* bot);
bool WalkMeetsMark(Player* bot, Position const& destination);
bool ReachMeleeMeetsMark(Player* bot);
}

#endif
