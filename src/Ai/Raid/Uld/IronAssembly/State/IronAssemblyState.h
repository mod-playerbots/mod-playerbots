/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDIRONASSEMBLYSTATE_H
#define PLAYERBOTS_ULDIRONASSEMBLYSTATE_H

#include "IronAssemblyCommon.h"
#include "ObjectGuid.h"
#include "RaidPredictiveHealing.h"
#include <ctime>
#include <unordered_map>

namespace UldIronAssembly
{
struct IronAssemblyLastRune
{
    bool taken = false;
    bool arrived = false;
    Position rune;
    time_t laidAt = 0;
    float heading = 0.0f;
    Position pull;
    Position tank;
    Position meltdown;
    uint32 electedAtMs = 0;
};

struct IronAssemblyEncounterState
{
    std::unordered_map<ObjectGuid, uint8> spreadSlots;
    GuidUnorderedSet meltdownRunners;
    ObjectGuid rezDruid{};
    ObjectGuid rezTank{};
    ObjectGuid natureTotemShaman{};
    PredictiveHealing::Prediction prediction;

    IronAssemblyLastRune lastRune;
    std::unordered_map<ObjectGuid, uint32> tankUpAtMs;
    int8 stackShiftHeading = -1;
    uint32 natureTotemElectTick = 0;
    uint32 steelbreakerAloneAtMs = 0;
    uint32 engagedAtMs = 0;
    uint32 refreshMs = 0;
};

IronAssemblyEncounterState const* IronAssemblyStateOf(Player const* bot);
void TickIronAssembly(PlayerbotAI* botAI);
void ResetIronAssemblyEncounter(PlayerbotAI* botAI);

void NoteSpikeHeal(Player* healer);

bool HoldsSpreadSlot(Player* bot);
bool SpreadSlotStale(Player* bot);
bool DropSpreadSlot(Player* bot);
}

#endif
