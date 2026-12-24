/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMTANKS_H
#define PLAYERBOTS_ULDTHORIMTANKS_H

#include "Position.h"
#include "ThorimCommon.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldThorim
{
inline constexpr float ULDUAR_THORIM_HUMAN_CALL_LOW_PCT = 50.0f;
inline constexpr float ULDUAR_THORIM_STRIKE_SWAP_TAKER_MIN_PCT = 50.0f;

struct ThorimEncounterState;

void ThorimTickHumanTankCalls(ThorimEncounterState& state, PlayerbotAI* botAI);

void ThorimTickAnchorTank(ThorimEncounterState& state, PlayerbotAI* botAI);
void TrackThorimUnreachable(ThorimEncounterState& state, PlayerbotAI* botAI);

bool IsThorimAnchorTank(Player const* bot);

bool ThorimTankSpotNeedsMove(PlayerbotAI* botAI, Player* bot, Position const& spot);
bool ThorimAtTankSpots(Player const* bot);

bool ThorimTankOnAnchor(PlayerbotAI* botAI, Player* bot);
bool ThorimTankBoundForOffTankSpot(PlayerbotAI* botAI, Player* bot);
bool ThorimTankWaitingOnHolder(PlayerbotAI* botAI, Player* bot);

Unit* ThorimUnreachableBy(PlayerbotAI* botAI, Player* bot);

bool ThorimUnreachableStep(Player* bot, Unit* boss, Position& out);

bool IsThorimStrikeSwapDue(PlayerbotAI* botAI, Player* bot);
bool IsThorimTankPickupDue(PlayerbotAI* botAI, Player* bot);
}

#endif
