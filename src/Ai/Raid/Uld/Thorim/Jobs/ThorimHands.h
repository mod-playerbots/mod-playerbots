/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMHANDS_H
#define PLAYERBOTS_ULDTHORIMHANDS_H

#include "Define.h"

class Player;
class PlayerbotAI;

namespace UldThorim
{
inline constexpr uint32 ULDUAR_THORIM_HAND_SCAN_INTERVAL_MS = 250;
inline constexpr uint32 ULDUAR_THORIM_HAND_ON_WAY_MS = 5000;
inline constexpr int32 ULDUAR_THORIM_HAND_SHIELD_MIN_MS = 6000;
inline constexpr int32 ULDUAR_THORIM_HAND_SHIELD_STRIKE_LEAD_MS = 2000;
inline constexpr int32 ULDUAR_THORIM_HAND_TANK_STRIKE_LEAD_MS = 12000;
inline constexpr int32 ULDUAR_THORIM_HAND_STRUCK_MS = 2000;
inline constexpr float ULDUAR_THORIM_HAND_TANK_MIN_PCT = 60.0f;

struct ThorimEncounterState;

void ThorimTickHands(ThorimEncounterState& state, PlayerbotAI* botAI);

bool ThorimHandOnHolder(ThorimEncounterState const& state, Player* holder);
bool ThorimHandReserved(PlayerbotAI* botAI);

Player* ThorimHandTarget(PlayerbotAI* botAI, Player* bot, uint32& spellId);
bool CastThorimHand(PlayerbotAI* botAI, Player* target, uint32 spellId);
}

#endif
