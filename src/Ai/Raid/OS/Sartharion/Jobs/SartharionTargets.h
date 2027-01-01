/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONTARGETS_H
#define _PLAYERBOT_SARTHARIONTARGETS_H

#include "SartharionFight.h"

namespace OsSartharion
{
struct SartharionEncounterState;

Unit* SartharionTarget(Player* bot);
Unit* ReengageTarget(Player* bot);
bool Reengage(Player* bot);
Unit* TranquilizeTarget(Player* bot);
bool SplashSparesWhelps(Player* bot);
bool WhelpInSplash(Player* bot, Unit* aimed);

Player* RedirectTank(Player* bot);
Unit* RedirectDump(Player* bot);
bool RedirectDue(Player* bot);

bool BossThreatBraked(Player* bot);
Unit* BrakedDrake(Player* bot);
void HoldSwingsWhenBraked(Player* bot, Unit* target);

void UpdateLooseBlazes(SartharionEncounterState& state, Player* bot);
void UpdateBossThreatBrake(SartharionEncounterState& state, Player* bot);
void UpdateDrakeThreatBrake(SartharionEncounterState& state, Player* bot);
}

#endif
