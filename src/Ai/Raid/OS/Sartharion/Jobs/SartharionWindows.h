/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONWINDOWS_H
#define _PLAYERBOT_SARTHARIONWINDOWS_H

#include "RaidBurstWindow.h"
#include "SartharionCommon.h"

#include <vector>

namespace OsSartharion
{
struct SartharionEncounterState;

enum class TankCooldownWindow : uint8
{
    Closed,
    Low,
    GiftWave,
    TormentWave,
    GiftAndTorment
};

int32 FlameBreathLeftMs(Player* bot);
bool SartharionDamageImmune(Player* bot);
bool UnderTwilightTorment(Player* bot);
bool UnderGiftAndTorment(Player* bot);
bool SartharionBurstWindowOpen(Player* bot);
bool ArdentDefenderReady(Player* tank);
bool LastTankDefensiveHeld(Player* tank);
bool DivineProtectionKeptForTorment(Player* tank);
TankCooldownWindow MainTankCooldownWindow(Player* bot);
bool MainTankButtonDue(Player* bot, TankCooldownWindow window);

RaidBurstWindow SartharionBurstWindow(PlayerbotAI* botAI);
bool ArmyHeldForWhelps(PlayerbotAI* botAI);
std::vector<uint32> const& SartharionOpenerBosses(PlayerbotAI* botAI);

void UpdateSartharionWindows(SartharionEncounterState& state, Player* bot);
}

#endif
