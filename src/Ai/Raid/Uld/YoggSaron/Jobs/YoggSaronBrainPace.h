/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_ULDYOGGSARONBRAINPACE_H
#define PLAYERBOTS_RAID_ULDYOGGSARONBRAINPACE_H

#include <algorithm>

namespace YoggSaronBrainPace
{
inline constexpr float GOAL_PCT = 30.0f;
inline constexpr float DEFAULT_PCT_PER_MS = 0.0006f;
inline constexpr unsigned MEASURE_MS = 3000;
inline constexpr float MEASURE_PCT = 2.0f;
inline constexpr unsigned RESTART_MS = 1000;
inline constexpr unsigned LUST_TRIP = 3;
inline constexpr float LUST_OVER_PCT = 53.0f;
inline constexpr unsigned LUST_MIN_LEFT_MS = 15000;

inline float PctPerMs(float lostPct, unsigned elapsedMs)
{
    return elapsedMs >= MEASURE_MS && lostPct >= MEASURE_PCT ? lostPct / static_cast<float>(elapsedMs)
                                                             : DEFAULT_PCT_PER_MS;
}

inline unsigned FinishMs(float healthPct, float pctPerMs)
{
    return healthPct > GOAL_PCT && pctPerMs > 0.0f ? static_cast<unsigned>((healthPct - GOAL_PCT) / pctPerMs) : 0;
}

inline bool FinishDue(float healthPct, float pctPerMs, unsigned leftMs, unsigned exitLeadMs, unsigned floorMs)
{
    return leftMs <= std::max(floorMs, exitLeadMs + RESTART_MS + FinishMs(healthPct, pctPerMs));
}

inline bool LustOnBrain(unsigned trip, float healthPct, unsigned keepers)
{
    return trip == LUST_TRIP && !keepers && healthPct > LUST_OVER_PCT;
}

inline bool LustWorth(unsigned leftMs, unsigned exitLeadMs) { return leftMs >= exitLeadMs + LUST_MIN_LEFT_MS; }
}

#endif
