/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAHEALING_H
#define PLAYERBOTS_ULDFREYAHEALING_H

#include "FreyaCommon.h"
#include "FreyaState.h"

#include <vector>

namespace UldFreya
{
inline constexpr float ULDUAR_FREYA_TANK_HEAL_REACH_MARGIN = 3.0f;
inline constexpr float ULDUAR_FREYA_TANK_HEAL_RING_STEP = 6.0f;

inline constexpr uint32 ULDUAR_FREYA_TANK_HEAL_GRACE_MS = 5000;

inline constexpr uint32 ULDUAR_FREYA_TANK_HEAL_LATCH_MS = 3000;

inline constexpr uint32 ULDUAR_FREYA_TANK_HEAL_RETRY_MS = 1000;

bool IsFreyaTankHealer(Player* player);

void UpdateFreyaTankHeal(FreyaTankHealState& heal, Player* bot, FreyaWaveState const& wave);

Player* GetFreyaTankToHeal(PlayerbotAI* botAI, Player* bot);

std::vector<EncounterHelpers::HazardCircle> GetFreyaTankHealHazards(PlayerbotAI* botAI, Player* tank);

bool IsFreyaTankHealSpotUsable(Player* bot, Player* tank, Position const& spot,
                               std::vector<EncounterHelpers::HazardCircle> const& hazards);

Position GetFreyaTankHealSpot(PlayerbotAI* botAI, Player* tank,
                              std::vector<EncounterHelpers::HazardCircle> const& hazards);

bool IsFreyaTankHealWalkDue(PlayerbotAI* botAI, Player* bot);
}

#endif
