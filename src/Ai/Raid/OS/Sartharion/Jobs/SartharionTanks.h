/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef _PLAYERBOT_SARTHARIONTANKS_H
#define _PLAYERBOT_SARTHARIONTANKS_H

#include "RaidRows.h"
#include "SartharionFight.h"

enum class TargetValueExclusionType : uint8;

namespace OsSartharion
{
struct SartharionEncounterState;

inline constexpr Point DRAG_CORNER = {3220.9905f, 485.262f};

bool PullDragOpen(Player* bot);
bool MainTankAwaitsBoss(Player* bot);
bool MainTankOnBoss(Player* bot);
bool MainTankKeepsTarget(Player* bot);
bool MainTankHolds(Player* bot);
bool HoldMainTank(RaidTankAction& act, Player* bot);

bool TankShapeshiftDue(Player* bot);
bool ShiftTankForm(Player* bot);
Unit* DemoralizeTarget(Player* bot);

bool OffTankAtPile(Player* bot);
bool LeavesDrakesToOffTank(Player* bot);
bool HoldsDrakeBesides(Player* tank, Unit const* except);
Point OffTankSpot(Player* bot, Unit* drake, bool inbound);
Point OffTankAnchor(Player* bot);
bool OffTankHolds(Player* bot);
bool HoldOffTank(RaidTankAction& act, Player* bot);
void AppendSartharionTargetExclusions(PlayerbotAI* botAI, GuidSet& exclusions, TargetValueExclusionType type);

bool RaidHasSecondOffTank(Player* bot);
void UpdateOffTankChase(SartharionEncounterState& state, Player* bot);
void UpdateOffTankHaul(SartharionEncounterState& state, Player* bot);
void WarnWithoutOffTank(SartharionEncounterState& state, Player* bot);
}

#endif
