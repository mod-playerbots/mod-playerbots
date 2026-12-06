/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMBALCONY_H
#define PLAYERBOTS_ULDTHORIMBALCONY_H

#include "Position.h"
#include "ThorimCommon.h"

class Player;
class PlayerbotAI;

namespace UldThorim
{
inline constexpr uint8 ULDUAR_THORIM_BALCONY_WAYPOINTS = 6;

inline constexpr float ULDUAR_THORIM_BALCONY_ARRIVE_TOLERANCE = 6.0f;

inline constexpr uint8 ULDUAR_THORIM_BALCONY_HOLD_SLOTS = 6;
inline constexpr float ULDUAR_THORIM_BALCONY_HOLD_TOLERANCE = 1.5f;

Position const& GetThorimBalconyWaypoint(uint8 index);
bool ThorimOnBalconySide(Player const* bot);
bool ThorimBalconyOpen(PlayerbotAI* botAI, Player* bot);
uint8 ThorimAdvanceBalconyStep(Player* bot);
bool ThorimBalconyHitAllowed(PlayerbotAI* botAI, Player* bot);

bool IsThorimBalconyAdvanceDue(PlayerbotAI* botAI, Player* bot);

struct ThorimEncounterState;
void RefreshThorimBalconyLookups(ThorimEncounterState& state, PlayerbotAI* botAI, Player* bot);
}

#endif
