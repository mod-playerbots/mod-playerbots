/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESSTATE_H
#define _PLAYERBOT_DRAKESSTATE_H

#include "OSShared.h"
#include "ObjectGuid.h"
#include <unordered_set>

class PlayerbotAI;

namespace OsDrakes
{
using namespace ObsidianSanctum;

struct DrakeSquad
{
    std::unordered_set<ObjectGuid> members;
    bool elected = false;
};

struct DrakesEncounterState
{
    uint32 refreshedMs = 0;
    DrakeSquad shadronSquad;
    DrakeSquad vesperonSquad;
    bool offTankWarned = false;
};

struct SoloDrake
{
    uint32 dataId;
    uint32 entry;
    uint32 disciple;
    DrakeSquad DrakesEncounterState::*squad;
};

inline constexpr SoloDrake TENEBRON = {
    .dataId = OS_DATA_TENEBRON,
    .entry = NpcId::Tenebron,
    .disciple = 0,
    .squad = nullptr,
};

inline constexpr SoloDrake SHADRON = {
    .dataId = OS_DATA_SHADRON,
    .entry = NpcId::Shadron,
    .disciple = NpcId::DiscipleOfShadron,
    .squad = &DrakesEncounterState::shadronSquad,
};

inline constexpr SoloDrake VESPERON = {
    .dataId = OS_DATA_VESPERON,
    .entry = NpcId::Vesperon,
    .disciple = NpcId::DiscipleOfVesperon,
    .squad = &DrakesEncounterState::vesperonSquad,
};

bool InDrakeSquad(Player* bot, SoloDrake const& drake);
void TickSoloDrake(PlayerbotAI* botAI, SoloDrake const& drake);
void ResetDrakesEncounter(PlayerbotAI* botAI);
}

#endif
