/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONTSUNAMI_H
#define _PLAYERBOT_SARTHARIONTSUNAMI_H

#include "SartharionCommon.h"

#include <limits>

class GameObject;

namespace OsSartharion
{
struct SartharionEncounterState;

struct TsunamiForecast
{
    TsunamiWave side = TsunamiWave::None;
    int32 dueMs = std::numeric_limits<int32>::max();
};

TsunamiWave ClassifyTsunamiWave(Player* bot);
void UpdateTsunamiClock(SartharionEncounterState& state, Player* bot);
TsunamiForecast TsunamiForecastFor(Player* bot);
bool LeapHeldByWave(PlayerbotAI* botAI);
bool WaveClearsY(float y, TsunamiWave wave);
bool OutrunsLeftWave(Player* bot, GameObject* portal);

CorridorGroup CorridorGroupFor(Player* bot);
float SafeCorridorY(Player* bot);
float CorridorHoldX(Player* bot);
float TankHoldX(Player* bot);
float CorridorToleranceFor(Player* bot);
float RaidLineX(Player* bot);
float RaidLineToleranceX(Player* bot);
}

#endif
