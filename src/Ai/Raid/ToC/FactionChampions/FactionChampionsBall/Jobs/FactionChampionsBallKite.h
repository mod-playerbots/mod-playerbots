/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSBALLKITE_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSBALLKITE_H

#include <vector>

#include "FactionChampionsBallState.h"
#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
void BreakChasedCasts(BallState& state, PlayerbotAI* botAI, std::vector<Player*> const& members, uint32 now);

bool FactionChampionsStaysPut(PlayerbotAI* botAI);

bool FactionChampionsKitesFrom(Player* member, Unit* champion);

bool FactionChampionsStepOff(PlayerbotAI* botAI, Position& spot);

bool FactionChampionsChased(PlayerbotAI* botAI, Position& spot);

bool FactionChampionsKite(PlayerbotAI* botAI, Position& spot);

bool FactionChampionsKiteHold(PlayerbotAI* botAI);

uint32 FactionChampionsSpeedBoost(PlayerbotAI* botAI);
}

#endif
