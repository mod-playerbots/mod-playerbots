/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_OSSEAMS_H
#define _PLAYERBOT_OSSEAMS_H

#include "OSData.h"
#include "RaidBurstWindow.h"
#include "RaidEncounter.h"
#include "RaidOpener.h"

#include <vector>

class PlayerbotAI;

namespace ObsidianSanctum
{
struct OsEncounterHooks
{
    EncounterDefinition const& (*definition)();
    RaidBurstWindow (*burstWindow)(PlayerbotAI* botAI) = nullptr;
    std::vector<uint32> const& (*openerBosses)(PlayerbotAI* botAI) = nullptr;
};

OsEncounterHooks const* OsLiveHooks(PlayerbotAI* botAI);

RaidBurstWindow OsLiveBurstWindow(PlayerbotAI* botAI);
std::vector<uint32> const& OsOpenerBosses(PlayerbotAI* botAI);

inline constexpr RaidOpenerConfig OS_OPENER{OS_MAP_ID, &OsOpenerBosses};

inline bool OsRaidWideGateOpen(PlayerbotAI* /*botAI*/, uint32 /*encounterId*/) { return true; }
inline bool OsRaidWideGateLive(PlayerbotAI* /*botAI*/, uint32 /*encounterId*/) { return false; }
inline constexpr EncounterGate OsRaidWideGate{&OsRaidWideGateOpen, &OsRaidWideGateLive, nullptr};

inline constexpr uint32 OS_BOSS_NONE = 255;
}

#endif
