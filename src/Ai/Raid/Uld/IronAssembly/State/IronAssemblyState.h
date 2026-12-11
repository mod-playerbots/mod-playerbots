/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYSTATE_H
#define PLAYERBOTS_ULDIRONASSEMBLYSTATE_H

#include "IronAssemblyCommon.h"
#include "ObjectGuid.h"

#include <unordered_map>

namespace UldIronAssembly
{
struct IronAssemblyEncounterState
{
    std::unordered_map<ObjectGuid, uint8> spreadSlots;

    int8 stackShiftHeading = -1;

    uint32 engagedAtMs = 0;

    GuidUnorderedSet meltdownRunners;

    ObjectGuid rezDruid{};
    ObjectGuid rezTank{};

    std::unordered_map<ObjectGuid, uint32> tankUpAtMs;

    ObjectGuid natureTotemShaman{};
    uint32 natureTotemElectMs = 0;

    uint32 refreshMs = 0;
};

IronAssemblyEncounterState const* IronAssemblyStateOf(Player const* bot);
void TickIronAssembly(PlayerbotAI* botAI);
void ResetIronAssemblyEncounter(PlayerbotAI* botAI);

bool IronAssemblyOpenerBurstWindowOpen(PlayerbotAI* botAI);

void ResetIronAssemblyEncounterState(Player* bot, bool clearInstance);
bool IronAssemblyEncounterStateIsStale(PlayerbotAI* botAI);
bool IronAssemblyBotHasEncounterState(Player* bot);
}

#endif
