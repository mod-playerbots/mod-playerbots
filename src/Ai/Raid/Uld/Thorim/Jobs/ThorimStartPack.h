/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMSTARTPACK_H
#define PLAYERBOTS_ULDTHORIMSTARTPACK_H

#include "Position.h"
#include "ThorimCommon.h"

class Player;
class PlayerbotAI;
class Unit;

namespace UldThorim
{
inline constexpr uint32 ULDUAR_THORIM_PACK_STALL_MS = 6000;
inline constexpr float ULDUAR_THORIM_PACK_SEEK_ARRIVED = 3.0f;
inline constexpr float ULDUAR_THORIM_PACK_SEEK_REACH = 5.0f;
inline constexpr int ULDUAR_THORIM_PACK_SIGHT_BEARINGS = 16;

bool ThorimStartPackOn(Player* bot);
bool ThorimFightingStartPack(PlayerbotAI* botAI, Player* bot);

Unit* ThorimPackSeekTarget(PlayerbotAI* botAI, Player* bot);
bool IsThorimPackSeekDue(PlayerbotAI* botAI, Player* bot);
bool ThorimPackSeekStep(PlayerbotAI* botAI, Player* bot, Position& out);

struct ThorimEncounterState;
void ThorimTickStartPack(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot);
}

#endif
