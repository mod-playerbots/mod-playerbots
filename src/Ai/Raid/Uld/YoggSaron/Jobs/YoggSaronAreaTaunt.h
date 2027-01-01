/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_YOGGSARONAREATAUNT_H
#define PLAYERBOTS_YOGGSARONAREATAUNT_H

#include "YoggSaronWalk.h"

namespace UldYoggSaron
{
struct YoggSaronEncounterState;

void YoggSaronTickAreaTaunt(YoggSaronEncounterState& state, Player* bot);
bool YoggSaronAreaTauntRunning(Player* bot);
bool YoggSaronAreaTaunted(Unit* guardian);
bool YoggSaronAreaTauntHolder(Player* player);
Player* YoggSaronAreaTauntOwner(Unit* guardian);
bool YoggSaronTankLeavesAreaTaunt(Player* bot, Unit* target);
bool YoggSaronAreaTauntStarting(Player* tank);
bool YoggSaronAreaTauntElected(Player* bot);
bool YoggSaronAreaTauntReserves(Player* paladin);
bool YoggSaronAreaTauntFormHeld(Player* bot);

bool AreaStageDue(Player* bot);
bool WalkToAreaStage(YoggSaronWalker& legs, Player* bot);
bool AreaCoverDue(Player* bot);
bool CastAreaCover(Player* bot);
bool AreaShoutDue(Player* bot);
bool CastAreaShout(Player* bot);
}

#endif
