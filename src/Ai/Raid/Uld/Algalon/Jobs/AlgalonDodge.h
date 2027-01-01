/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONDODGE_H
#define PLAYERBOTS_ULDALGALONDODGE_H

#include "AlgalonCommon.h"

namespace UldAlgalon
{
bool AlgalonCosmicSmashThreatens(Player* bot);
bool AlgalonCosmicSmashMarkerNear(Player* bot, Position const& spot, float radius);
bool AlgalonDyingStarThreatens(Player* bot);
bool AlgalonSmashHoldsGround(Player* bot);
bool AlgalonWalkEntersField(Player* bot, Position const& to,
                            float standClearance = ULDUAR_ALGALON_FIELD_STAND_CLEARANCE);
bool AlgalonWalkMeetsDodge(Player* bot, Position const& to);
std::optional<Position> AlgalonWalkAround(Player* bot, Position const& to);

bool IsAlgalonCosmicSmashDue(Player* bot);
bool DodgeSmash(RaidWalkAction& self, Player* bot, Position& walk);
bool IsAlgalonLeaveBlackHoleDue(Player* bot);
bool LeaveBlackHole(RaidWalkAction& self, Player* bot, Position& walk);
}

#endif
