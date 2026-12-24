/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONDEFENSIVES_H
#define _PLAYERBOT_SARTHARIONDEFENSIVES_H

#include "RaidResistAura.h"
#include "SartharionCommon.h"

namespace OsSartharion
{
inline constexpr float OFF_TANK_COOLDOWN_PCT = 40.0f;

uint8 SartharionResistSchools(PlayerbotAI* botAI, uint8 previous);
bool SartharionResistPaladinHolding(PlayerbotAI* botAI);

inline constexpr RaidResistAuraConfig SARTHARION_RESIST_AURA{OS_MAP_ID, &SartharionResistSchools, nullptr};

bool MainTankFireAuraDuty(PlayerbotAI* botAI);
bool MainTankFireAuraMissing(PlayerbotAI* botAI);

uint32 NextMainTankButton(PlayerbotAI* botAI);

bool OffTankCooldownWindowOpen(Player* bot);
bool RealmDefensiveWindowOpen(PlayerbotAI* botAI);
bool HealerHoldsDamage(Player* bot);

void CallHumanTanks(Player* sender);
}

#endif
