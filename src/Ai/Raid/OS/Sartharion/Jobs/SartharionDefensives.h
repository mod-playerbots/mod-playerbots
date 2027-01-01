/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONDEFENSIVES_H
#define _PLAYERBOT_SARTHARIONDEFENSIVES_H

#include "RaidBurstWindow.h"
#include "RaidResistAura.h"
#include "SartharionFight.h"

class Spell;

namespace OsSartharion
{
struct SartharionEncounterState;

Spell* FlameBreathCast(Unit* boss);
int32 FlameBreathLeftMs(Player* bot);
bool UnderGiftAndTorment(Player* bot);
bool ArdentDefenderReady(Player* tank);
bool LastTankDefensiveHeld(Player* tank);
bool DivineProtectionKeptForTorment(Player* tank);

uint32 MainTankButton(Player* bot);
uint32 OffTankButton(Player* bot);
uint32 RealmButton(Player* bot);
void CallHumanTanks(Player* sender);

uint8 SartharionResistSchools(PlayerbotAI* botAI, uint8 previous);
bool SartharionResistPaladinHolding(PlayerbotAI* botAI);
inline constexpr RaidResistAuraConfig SARTHARION_RESIST_AURA{OS_MAP_ID, &SartharionResistSchools, nullptr};
bool MainTankFireAuraDuty(Player* bot);
bool MainTankFireAuraMissing(Player* bot);

RaidBurstWindow SartharionBurstWindow(PlayerbotAI* botAI);
bool ArmyHeldForWhelps(Player* bot);
void UpdateSartharionWindows(SartharionEncounterState& state, Player* bot);
}

#endif
