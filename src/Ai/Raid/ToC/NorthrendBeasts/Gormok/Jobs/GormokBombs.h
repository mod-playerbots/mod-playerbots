/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCGORMOKBOMBS_H
#define PLAYERBOTS_TOCGORMOKBOMBS_H

#include <vector>

#include "GormokCommon.h"
#include "Position.h"

namespace ToCNorthrendBeasts
{
struct FireBombCache;

bool GetFireBombDodgeAnchor(PlayerbotAI* botAI, Position& anchor);

void GetFireBombs(PlayerbotAI* botAI, std::vector<Position>& young, std::vector<Position>& old);

bool IsInFireBombImpact(PlayerbotAI* botAI);

bool ClearsBombs(Position const& spot, std::vector<Position> const& bombs, float clearance);
void ScanFireBombs(PlayerbotAI* botAI, Map* map, FireBombCache& cache);
}

#endif
