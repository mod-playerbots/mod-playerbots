/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCICEHOWLCHARGE_H
#define PLAYERBOTS_TOCICEHOWLCHARGE_H

#include <vector>

#include "EncounterHelpers.h"
#include "IcehowlCommon.h"
#include "Position.h"

namespace ToCNorthrendBeasts
{
struct IcehowlChargeState;

bool IcehowlChargeLatched(PlayerbotAI* botAI, Position& start, Position& end);

bool IcehowlChargeCycleActive(PlayerbotAI* botAI);

float DistanceToIcehowlCharge(PlayerbotAI* botAI, float x, float y);

float DistanceToIcehowlLane(Position const& start, Position const& end, float x, float y);

inline constexpr float ICEHOWL_DAZE_NITRO_FROM = 10.0f;
inline constexpr int32 ICEHOWL_DAZE_NITRO_MIN_LEFT_MS = 3000;

bool IcehowlDazeNitroDue(PlayerbotAI* botAI);

Position FindLaneClearSpot(Player* bot, Position const& start, Position const& end, float clearance,
                           std::vector<EncounterHelpers::HazardCircle> const& pools,
                           EncounterHelpers::HazardSweepCache* sweep);
bool InAnyCircle(std::vector<EncounterHelpers::HazardCircle> const& circles, Position const& at);
void RefreshCharge(PlayerbotAI* botAI, IcehowlChargeState& state);
}

#endif
