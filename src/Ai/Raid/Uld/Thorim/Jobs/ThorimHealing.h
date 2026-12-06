/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDTHORIMHEALING_H
#define PLAYERBOTS_ULDTHORIMHEALING_H

#include "Define.h"

class Player;
class PlayerbotAI;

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

void ThorimTickUnbalancingStrike(ThorimEncounterState& state, PlayerbotAI* botAI);
bool ThorimNextStrikeAheadMs(ThorimEncounterState const& state, int32& aheadMs);
bool ThorimStrikeMissedSince(ThorimEncounterState const& state, uint32 sinceMs);
Player* ThorimStrikeHealTarget(PlayerbotAI* botAI, Player* bot, uint32& untilMs);
bool CastThorimStrikeHeal(PlayerbotAI* botAI, Player* holder, uint32 untilMs);
Player* ThorimSlowDispelTarget(PlayerbotAI* botAI, Player* bot, char const*& spell);
bool CastThorimSlowDispel(PlayerbotAI* botAI, Player* walker, char const* spell);
bool ThorimInnervateSaved(PlayerbotAI* botAI);
Player* ThorimInnervateTarget(PlayerbotAI* botAI, Player* bot);
bool CastThorimInnervate(PlayerbotAI* botAI, Player* healer);
}

#endif
