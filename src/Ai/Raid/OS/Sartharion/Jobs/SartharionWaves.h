/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONWAVES_H
#define _PLAYERBOT_SARTHARIONWAVES_H

#include "RaidRows.h"
#include "SartharionFight.h"
#include <limits>

namespace OsSartharion
{
struct SartharionEncounterState;

struct WaveForecast
{
    Wave side = Wave::None;
    int32 dueMs = std::numeric_limits<int32>::max();
};

void UpdateWaveClock(SartharionEncounterState& state, Player* bot);
WaveForecast ForecastFor(Player* bot);
bool LeapHeldByWave(Player* bot);
bool OutrunsLeftWave(Player* bot, GameObject* portal);

Stand Walk(Point at, float tolerance = CORRIDOR_ARRIVAL_TOLERANCE);
Stand Dash(Point at, float tolerance = 0.0f);
Point Settled(Player* bot, Point at);
Point CorridorFor(Player* bot);
float CorridorTolerance(Player* bot);
Stand RaidLine(Player* bot);

bool FissureBlocks(Player* bot, Point at);
SartharionMechanic MechanicOf(Player* bot);
bool DodgeLive(Player* bot);

std::optional<Stand> PlatformReturn(Player* bot);
std::optional<Stand> WaveDodge(Player* bot);
std::optional<Stand> FissureStep(Player* bot);
std::optional<Stand> RaidHold(Player* bot);
}

#endif
