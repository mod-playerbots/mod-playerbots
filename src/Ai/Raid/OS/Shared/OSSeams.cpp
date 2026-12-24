/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSSeams.h"

#include "Drakes.h"
#include "OSDefinitions.h"
#include "Sartharion.h"

namespace ObsidianSanctum
{
namespace
{
std::vector<OsEncounterHooks> const& HookRows()
{
    static std::vector<OsEncounterHooks> const rows = {
        {&OsSartharionDefinition, &SartharionBurstWindow, &SartharionOpenerBosses},
        {&OsTenebronDefinition, nullptr, &TenebronOpenerBosses},
        {&OsShadronDefinition, &ShadronBurstWindow, &ShadronOpenerBosses},
        {&OsVesperonDefinition, nullptr, &VesperonOpenerBosses},
    };
    return rows;
}
}

OsEncounterHooks const* OsLiveHooks(PlayerbotAI* botAI)
{
    for (OsEncounterHooks const& row : HookRows())
        if (row.definition().Live(botAI))
            return &row;

    return nullptr;
}

RaidBurstWindow OsLiveBurstWindow(PlayerbotAI* botAI)
{
    OsEncounterHooks const* live = OsLiveHooks(botAI);
    return live && live->burstWindow ? live->burstWindow(botAI) : RaidBurstWindow();
}

std::vector<uint32> const& OsOpenerBosses(PlayerbotAI* botAI)
{
    static std::vector<uint32> const none;
    OsEncounterHooks const* live = OsLiveHooks(botAI);
    return live && live->openerBosses ? live->openerBosses(botAI) : none;
}
}
