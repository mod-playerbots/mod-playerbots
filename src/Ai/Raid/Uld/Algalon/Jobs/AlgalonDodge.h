/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONDODGE_H
#define PLAYERBOTS_ULDALGALONDODGE_H

#include <vector>

#include "AlgalonCommon.h"
#include "EncounterHelpers.h"
#include "ObjectGuid.h"
#include "Position.h"

class Player;
class PlayerbotAI;

namespace UldAlgalon
{
Position FindAlgalonSmashDodge(Player* bot);
Position FindAlgalonFieldExit(Player* bot);
bool IsAlgalonCosmicSmashDue(PlayerbotAI* botAI, Player* bot);
bool IsAlgalonLeaveBlackHoleDue(PlayerbotAI* botAI, Player* bot);

bool AlgalonUnderStarNear(Player* bot, float radius);
bool AlgalonCosmicSmashThreatens(Player* bot);
bool AlgalonDyingStarThreatens(Player* bot);
bool AlgalonCosmicSmashMarkerNear(PlayerbotAI* botAI, Position const& spot, float radius);
bool AlgalonSmashHoldsGround(Player* bot);
std::vector<EncounterHelpers::HazardCircle> GetAlgalonDodgeHazards(Player* bot, float markerClearance);
bool AlgalonPathCrossesHole(Player* bot, float x, float y, float clearance = ULDUAR_ALGALON_HOLE_PATH_CLEARANCE);
bool AlgalonWalkEntersField(Player* bot, float x, float y,
                            float standClearance = ULDUAR_ALGALON_FIELD_STAND_CLEARANCE);
bool AlgalonWalkAround(Player* bot, Position const& to, Position& next);
bool AlgalonPhasedInField(Player* bot);
}

#endif
