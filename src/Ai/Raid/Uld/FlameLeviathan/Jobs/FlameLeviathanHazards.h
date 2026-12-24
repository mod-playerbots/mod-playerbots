/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANHAZARDS_H
#define PLAYERBOTS_ULDFLAMELEVIATHANHAZARDS_H

#include <vector>

#include "FlameLeviathanState.h"

namespace UldFlameLeviathan
{
void TickHodirsFury(FlameLeviathanState& state, PlayerbotAI* botAI, Player* bot);
bool LegClearOfHazards(Unit* vehicle, Position const& from, Position const& to, std::vector<Unit*> const& hazards,
                       float margin);
float FlameLeviathanHazardReach(Unit* hazard, Unit* vehicle);
bool FlameLeviathanFuryArmed(Player* bot, Unit* reticle);
Unit* GetFlameLeviathanNearestTowerHazard(PlayerbotAI* botAI, Unit* from, uint32 towerMask,
                                          float margin = ULDUAR_FL_TOWER_HAZARD_MARGIN, uint32 strictMask = 0);
void GetFlameLeviathanTowerHazards(PlayerbotAI* botAI, Unit* from, uint32 towerMask, float radius,
                                   std::vector<Unit*>& out);
Unit* GetFlameLeviathanNearestTowerHazard(FlameLeviathanSight& sight, Unit* from, uint32 towerMask,
                                          float margin = ULDUAR_FL_TOWER_HAZARD_MARGIN, uint32 strictMask = 0);
void GetFlameLeviathanTowerHazards(FlameLeviathanSight& sight, Unit* from, uint32 towerMask, float radius,
                                   std::vector<Unit*>& out);
}

#endif
