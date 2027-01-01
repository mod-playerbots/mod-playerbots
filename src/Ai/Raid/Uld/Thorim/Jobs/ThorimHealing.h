/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMHEALING_H
#define PLAYERBOTS_ULDTHORIMHEALING_H

#include "ThorimCommon.h"

namespace UldThorim
{
inline constexpr uint32 ULDUAR_THORIM_UNBALANCING_STRIKE_PERIOD_MS = 20000;
inline constexpr uint32 ULDUAR_THORIM_STRIKE_NEW_MS = 5000;
inline constexpr uint32 ULDUAR_THORIM_STRIKE_SCAN_INTERVAL_MS = 250;
inline constexpr uint32 ULDUAR_THORIM_STRIKE_HEAL_LEAD_MS = 3000;
inline constexpr uint32 ULDUAR_THORIM_STRIKE_HEAL_SLACK_MS = 1000;
inline constexpr uint32 ULDUAR_THORIM_STRIKE_HEAL_FROM_MS = 85000;
inline constexpr float ULDUAR_THORIM_STRIKE_HEAL_TOP_PCT = 95.0f;
inline constexpr float ULDUAR_THORIM_INNERVATE_MANA_PCT = 40.0f;

struct ThorimEncounterState;

void ThorimTickUnbalancingStrike(ThorimEncounterState& state, Player* bot);
std::optional<int32> ThorimNextStrikeAheadMs(ThorimEncounterState const& state);
bool ThorimStrikeMissedSince(ThorimEncounterState const& state, uint32 sinceMs);
bool ThorimHealHeldForChain(Player* bot);
bool ThorimStrikeHealDue(Player* bot);
bool CastThorimStrikeHeal(Player* bot);
Player* ThorimSlowDispelTarget(Player* bot);
bool CastThorimSlowDispel(Player* bot);
bool ThorimInnervateSaved(Player* bot);
Player* ThorimInnervateTarget(Player* bot);
bool CastThorimInnervate(Player* bot);
}

#endif
