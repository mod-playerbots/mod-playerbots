/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_OSSEAMS_H
#define _PLAYERBOT_OSSEAMS_H

#include "OSData.h"
#include "RaidBurstWindow.h"
#include "RaidOpener.h"
#include <vector>

class PlayerbotAI;

namespace ObsidianSanctum
{
bool OsRedirectsKeptForPull(PlayerbotAI* botAI);
RaidBurstWindow OsLiveBurstWindow(PlayerbotAI* botAI);
std::vector<uint32> const& OsOpenerBosses(PlayerbotAI* botAI);

inline constexpr RaidOpenerConfig OS_OPENER{OS_MAP_ID, &OsOpenerBosses};
}

#endif
