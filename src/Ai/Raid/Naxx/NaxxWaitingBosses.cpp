/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AreaDefines.h"
#include "RaidWaitingPlaces.h"

namespace
{
constexpr uint32 NPC_GLUTH = 15932;
constexpr uint32 NPC_KELTHUZAD = 15990;
}

void AddNaxxWaitingBosses()
{
    // these bosses attack all players within 50 yards, so bots at the usual waiting places start the fight
    RegisterRaidWaitingBosses(
        MAP_NAXXRAMAS, {{.entry = NPC_GLUTH, .noCountdown = true}, {.entry = NPC_KELTHUZAD, .noCountdown = true}});
}
