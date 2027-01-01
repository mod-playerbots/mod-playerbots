/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMTANKS_H
#define PLAYERBOTS_ULDTHORIMTANKS_H

#include "ThorimCommon.h"

namespace UldThorim
{
inline constexpr float ULDUAR_THORIM_HUMAN_CALL_LOW_PCT = 50.0f;
inline constexpr float ULDUAR_THORIM_STRIKE_SWAP_TAKER_MIN_PCT = 50.0f;
inline constexpr uint32 ULDUAR_THORIM_REDIRECT_WINDOW_MS = 40000;
inline constexpr float ULDUAR_THORIM_TRICKS_RANGE = 20.0f;
inline constexpr float ULDUAR_THORIM_MISDIRECTION_RANGE = 100.0f;

struct ThorimEncounterState;

void ThorimTickHumanTankCalls(ThorimEncounterState& state, Player* bot);
void ThorimTickAnchorTank(ThorimEncounterState& state, Player* bot);
void TrackThorimUnreachable(ThorimEncounterState& state, Player* bot);

bool IsThorimAnchorTank(Player const* bot);
bool ThorimTankSpotNeedsMove(Player* bot, Position const& spot);
bool ThorimTauntWouldSteal(Player* bot);
bool ThorimTankOnAnchor(Player* bot);
bool ThorimTankTowing(Player* bot);
bool ThorimTankBoundForOffTankSpot(Player* bot);
bool ThorimTankWaitingOnHolder(Player* bot);
bool ThorimWaitingTankSwings(Player* bot);
Spot ThorimUnreachableStep(Player* bot);
bool IsThorimStrikeSwapDue(Player* bot);
bool IsThorimTankPickupDue(Player* bot);
bool ThorimRedirectWindow(Player* bot);
Player* ThorimRedirectTank(Player* bot);
bool IsThorimRedirectDue(Player* bot);

bool StepBackIntoReach(RaidWalkAction& self, Player* bot);
bool TakeThorimOnStrike(RaidTankAction& self, Player* bot);
bool PickThorimUp(RaidTankAction& self, Player* bot);
}

#endif
