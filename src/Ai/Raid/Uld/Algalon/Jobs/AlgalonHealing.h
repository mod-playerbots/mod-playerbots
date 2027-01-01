/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDALGALONHEALING_H
#define PLAYERBOTS_ULDALGALONHEALING_H

#include "AlgalonState.h"

namespace UldAlgalon
{
void EnsureTankHealers(Player* bot, Creature* boss, AlgalonEncounterState& state);
bool IsAlgalonTankHealer(Player* bot);
bool IsAlgalonTankHealCriticalDue(Player* bot);
bool IsAlgalonTankHealDue(Player* bot);
bool HealTanks(Player* bot);
bool IsAlgalonHealerFirstDue(Player* bot);
bool HealUnderLine(Player* bot);
bool IsAlgalonTankBeaconDue(Player* bot);
bool BeaconTank(Player* bot);
}

#endif
