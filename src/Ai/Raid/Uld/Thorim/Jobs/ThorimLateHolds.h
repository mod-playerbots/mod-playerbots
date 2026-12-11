/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMLATEHOLDS_H
#define PLAYERBOTS_ULDTHORIMLATEHOLDS_H

#include <string>
#include <vector>

#include "Define.h"

class Player;
class PlayerbotAI;

namespace UldThorim
{
inline constexpr uint32 ULDUAR_THORIM_LATE_HOLD_STACKS = 6;
inline constexpr uint32 ULDUAR_THORIM_LATE_HOLD_PALADIN_STACKS = 10;
inline constexpr uint32 ULDUAR_THORIM_LATE_HOLD_FALLBACK_STACKS = 5;
inline constexpr uint32 ULDUAR_THORIM_LATE_HOLD_SCAN_INTERVAL_MS = 250;
inline constexpr uint32 ULDUAR_THORIM_LATE_HOLD_OPEN_MS = 5000;
inline constexpr uint32 ULDUAR_THORIM_LATE_HOLD_EXTERNAL_GRACE_MS = 2000;
inline constexpr float ULDUAR_THORIM_LATE_HOLD_EXTERNAL_LOW_PCT = 40.0f;
inline constexpr float ULDUAR_THORIM_LATE_HOLD_LAY_ON_HANDS_PCT = 20.0f;

struct ThorimEncounterState;

void ThorimTickLateHolds(ThorimEncounterState& state, PlayerbotAI* botAI);

bool ThorimLateHoldsAhead(PlayerbotAI* botAI);
bool ThorimLateHoldsNear(PlayerbotAI* botAI);
bool ThorimLateHoldWrathHeld(PlayerbotAI* botAI);
bool ThorimOverdrawsExternal(PlayerbotAI* botAI, uint32 spellId);
std::vector<std::string> ThorimLateHoldCooldownNames();
std::vector<std::string> ThorimLateHoldExternalNames();

std::vector<uint32> ThorimLateHoldCooldowns(PlayerbotAI* botAI, Player* bot);
bool CastThorimLateHoldCooldown(PlayerbotAI* botAI, std::vector<uint32> const& spellIds);
uint32 ThorimLateHoldOpenerFor(Player* tank);
uint32 ThorimLateHoldCallFor(Player* tank);
uint32 ThorimLateHoldOpenStacks(Player const* tank);
bool ThorimHoldBare(ThorimEncounterState const& state, Player* holder);

Player* ThorimLateHoldExternalTarget(PlayerbotAI* botAI, Player* bot, char const*& spell);
bool CastThorimLateHoldExternal(PlayerbotAI* botAI, Player* holder, char const* spell);
}

#endif
