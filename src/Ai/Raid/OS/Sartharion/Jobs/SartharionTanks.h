/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONTANKS_H
#define _PLAYERBOT_SARTHARIONTANKS_H

#include "ObjectGuid.h"
#include "SartharionCommon.h"

enum class TargetValueExclusionType : uint8;

namespace OsSartharion
{
struct SartharionEncounterState;

bool MainTankDragDone(Player* bot);
uint32 MainTankDragArrivedMs(Player* bot);
uint32 MainTankDragStartedMs(Player* bot);

Unit* DemoralizeTargetFor(PlayerbotAI* botAI);
bool MainTankKeepsTarget(PlayerbotAI* botAI);

bool RaidHasSecondOffTank(Player* bot);
bool LeavesDrakesToOffTank(Player* bot);
bool OffTankAtPile(Player* bot);
Unit* PileAddFor(Player* bot);
bool DrakeTauntWasted(Player* bot, Unit* drake);
void AppendSartharionTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions, TargetValueExclusionType type);

void WarnWithoutOffTank(SartharionEncounterState& state, Player* bot);
}

#endif
