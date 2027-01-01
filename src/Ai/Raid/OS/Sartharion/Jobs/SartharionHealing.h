/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONHEALING_H
#define _PLAYERBOT_SARTHARIONHEALING_H

#include "SartharionFight.h"

namespace OsSartharion
{
struct SartharionEncounterState;

inline constexpr uint32 SPELL_BEACON_OF_LIGHT = 53563;
inline constexpr uint32 SPELL_GUARDIAN_SPIRIT = 47788;

Player* BeaconDutyBot(Player* bot);
bool BeaconOnMainTank(Player* bot);
Player* BeaconDue(Player* bot);

bool GuardianSpiritKept(Player* bot);
Player* GuardianSpiritDue(Player* bot);
void InterruptForGuardianSpirit(Player* bot);

bool WaveHotDue(Player* bot);
bool CastWaveHot(Player* bot);

void UpdatePrediction(SartharionEncounterState& state, Player* bot);
bool SpikeHealDue(Player* bot);
bool CastSpikeHeal(Player* bot);
bool HealAheadDue(Player* bot);
bool CastHealAhead(Player* bot);
}

#endif
