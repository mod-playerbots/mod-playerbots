/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJORMUNGARSTANKS_H
#define PLAYERBOTS_TOCJORMUNGARSTANKS_H

#include <vector>

#include "JormungarsCommon.h"

namespace ToCNorthrendBeasts
{
bool IsWormSpewing(PlayerbotAI* botAI, Unit* worm);
bool IsWormSpewingAtOtherTank(PlayerbotAI* botAI, Unit* worm);

struct WormDragPlan
{
    std::vector<EncounterHelpers::HazardCircle> hazards;
    std::vector<EncounterHelpers::HazardCircle> poolsOnly;
    Position preferNear;
    bool edge = false;
};
bool GetMobileWormDrag(PlayerbotAI* botAI, Unit* worm, WormDragPlan& plan);
bool MobileWormDragWaits(PlayerbotAI* botAI);

bool OnWormFloor(float x, float y);
bool OnWormEdge(float x, float y);
}

#endif
