/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSTARGETS_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSTARGETS_H

#include <functional>
#include <vector>

#include "FactionChampionsState.h"
#include "Position.h"

class Player;
class PlayerbotAI;
class Unit;

namespace ToCFactionChampionsFight
{
void ScanChampions(FactionChampionsState& state, Player* bot);
void UpdatePack(FactionChampionsState& state, uint32 now);
Champion const* BlobHealer(FactionChampionsState const& state);
void UpdateDanger(FactionChampionsState& state);
void UpdateKillLatch(FactionChampionsState& state);

Unit* FactionChampionsKillTarget(PlayerbotAI* botAI);

Unit* FactionChampionsSuspendedTarget(PlayerbotAI* botAI);

Unit* FactionChampionsNextTarget(PlayerbotAI* botAI, std::function<bool(Unit*)> const& accept);

std::vector<Unit*> FactionChampionsInCombat(PlayerbotAI* botAI);

bool FactionChampionsFocusBot(PlayerbotAI* botAI);

bool FactionChampionsIced(PlayerbotAI* botAI, Unit* champion);

bool FactionChampionsPack(PlayerbotAI* botAI, Position& anchor, Position& centre);

bool FactionChampionsIsPulled(PlayerbotAI* botAI, Unit* champion);

bool FactionChampionsKillTargetOut(PlayerbotAI* botAI);

bool FactionChampionsIsEscapee(PlayerbotAI* botAI, Unit* champion);

bool FactionChampionsFearWindowActive(PlayerbotAI* botAI);

Unit* FactionChampionsBlobHealer(PlayerbotAI* botAI);

Unit* FactionChampionsDangerTarget(PlayerbotAI* botAI);
}

#endif
