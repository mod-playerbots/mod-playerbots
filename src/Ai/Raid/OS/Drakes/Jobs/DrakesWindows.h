/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESWINDOWS_H
#define _PLAYERBOT_DRAKESWINDOWS_H

#include "DrakesCommon.h"
#include "RaidBurstWindow.h"

#include <vector>

namespace OsDrakes
{
RaidBurstWindow ShadronBurstWindow(PlayerbotAI* botAI);

std::vector<uint32> const& TenebronOpenerBosses(PlayerbotAI* botAI);
std::vector<uint32> const& ShadronOpenerBosses(PlayerbotAI* botAI);
std::vector<uint32> const& VesperonOpenerBosses(PlayerbotAI* botAI);
}

#endif
