/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMBALCONY_H
#define PLAYERBOTS_ULDTHORIMBALCONY_H

#include "ThorimCommon.h"

namespace UldThorim
{
inline constexpr uint8 ULDUAR_THORIM_BALCONY_WAYPOINTS = 6;

inline constexpr float ULDUAR_THORIM_BALCONY_ARRIVE_TOLERANCE = 6.0f;
inline constexpr float ULDUAR_THORIM_BALCONY_CORNER_TOLERANCE = 2.0f;

inline constexpr float ULDUAR_THORIM_BALCONY_TANK_AT_JUMP = 10.0f;
inline constexpr int32 ULDUAR_THORIM_DOMINION_LEAD_MS = 6000;
inline constexpr int32 ULDUAR_THORIM_DOMINION_MISSED_WAIT_MS = 130000;

inline constexpr uint8 ULDUAR_THORIM_BALCONY_HOLD_SLOTS = 6;
inline constexpr float ULDUAR_THORIM_BALCONY_HOLD_TOLERANCE = 1.5f;

struct ThorimEncounterState;

bool ThorimOnBalconySide(Player const* bot);
bool ThorimBalconyHitAllowed(Player* bot);
bool ThorimBalconyHeld(Player* bot);
bool IsThorimBalconyAdvanceDue(Player* bot);
bool ThorimBalconyWalk(Player* bot);
bool ThorimBalconyCatRun(Player* bot);
void RefreshThorimBalconyLookups(ThorimEncounterState& state, Player* bot);

bool AdvanceOnBalcony(RaidWalkAction& self, Player* bot);
}

#endif
