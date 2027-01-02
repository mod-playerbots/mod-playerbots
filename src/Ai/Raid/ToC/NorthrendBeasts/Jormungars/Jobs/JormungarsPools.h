/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJORMUNGARSPOOLS_H
#define PLAYERBOTS_TOCJORMUNGARSPOOLS_H

#include <vector>

#include "JormungarsCommon.h"

namespace ToCNorthrendBeasts
{
std::vector<EncounterHelpers::HazardCircle> GetSlimePoolCircles(PlayerbotAI* botAI, uint32 ticks, float pad);
Position PushOutOfSlimePools(PlayerbotAI* botAI, Position const& spot);
bool InSlimePoolWithoutWorms(PlayerbotAI* botAI);
bool FindSlimePoolExit(PlayerbotAI* botAI, Position& spot);
}

#endif
