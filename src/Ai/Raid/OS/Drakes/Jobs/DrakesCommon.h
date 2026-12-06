/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_DRAKESCOMMON_H
#define _PLAYERBOT_DRAKESCOMMON_H

#include "OSData.h"
#include "OSShared.h"
#include "Position.h"

#include <vector>

class Creature;
class Player;
class PlayerbotAI;
class Unit;

namespace OsDrakes
{
using namespace ObsidianSanctum;

enum class SoloDrake : uint8
{
    Tenebron,
    Shadron,
    Vesperon
};

inline constexpr float DRAKE_FIGHT_RADIUS = 80.0f;
inline constexpr float DRAKE_FISSURE_CLEAR_RADIUS = 8.0f;
inline constexpr float DRAKE_FISSURE_SWEEP_RADIUS = 25.0f;
inline constexpr float DRAKE_PORTAL_REACH = 60.0f;
inline constexpr float DRAKE_TANK_COOLDOWN_PCT = 40.0f;

inline constexpr uint32 SPELL_GIFT_OF_TWILIGHT_SHADOW = 57835;

uint32 DrakeDataId(SoloDrake drake);
uint32 DrakeEntry(SoloDrake drake);
uint32 DiscipleEntry(SoloDrake drake);

bool SoloDrakeFightLive(Player* bot, SoloDrake drake);
Creature* GetSoloDrake(Player* bot, SoloDrake drake);
Creature* SoloDrakeAnyPhase(Player* bot, SoloDrake drake);

Unit* FindNearDrakeUnit(Player* bot, std::vector<uint32> const& entries, float radius, bool requireSelectable = true);
}

#endif
