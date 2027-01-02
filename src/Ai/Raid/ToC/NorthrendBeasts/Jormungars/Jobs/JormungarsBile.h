/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJORMUNGARSBILE_H
#define PLAYERBOTS_TOCJORMUNGARSBILE_H

#include <vector>

#include "JormungarsState.h"

namespace ToCNorthrendBeasts
{
std::vector<EncounterHelpers::HazardCircle> HealerReach(PlayerbotAI* botAI, Player* bot,
                                                       JormungarsState const& state, uint32 now, float slack);
bool InHealerReach(std::vector<EncounterHelpers::HazardCircle> const& reach, float x, float y);
void DealBileScatter(PlayerbotAI* botAI, Map* map, JormungarsState& state, uint32 now);
}

#endif
