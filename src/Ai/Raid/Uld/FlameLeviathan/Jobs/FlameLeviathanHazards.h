/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANHAZARDS_H
#define PLAYERBOTS_ULDFLAMELEVIATHANHAZARDS_H

#include "FlameLeviathanState.h"

namespace UldFlameLeviathan
{
void TickHodirsFury(FlameLeviathanState& state, Player* bot);
float HazardReach(Unit* hazard, Unit* hull);
Unit* HazardAtHull(Player* bot, uint32 strictTowers = 0);
std::vector<Unit*> ArenaHazards(Player* bot);
std::vector<Unit*> HazardsNear(Player* bot, uint32 towers, float radius = ULDUAR_FL_TOWER_HAZARD_CLEAR_SCAN);
bool LegClear(Unit* hull, Position const& from, Position const& to, std::vector<Unit*> const& hazards, float margin);
bool AheadClear(Unit* hull, Position const& goal, float upTo, std::vector<Unit*> const& hazards, float margin);
bool SpotClear(Unit* hull, Position const& spot, std::vector<Unit*> const& hazards, float margin);
}

#endif
