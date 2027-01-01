/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_ULDYOGGSARONTHREATGATE_H
#define PLAYERBOTS_RAID_ULDYOGGSARONTHREATGATE_H

namespace YoggSaronThreatGate
{
inline constexpr float START_SHARE = 0.8f;
inline constexpr float KEEP_SHARE = 0.95f;
inline constexpr float MELEE_TAKEOVER = 1.1f;
inline constexpr float LANDING_MARGIN = 15000.0f;
inline constexpr float SETTLED_MARGIN = 20000.0f;

inline bool MayHit(float own, float tank, bool holding)
{
    return own < (holding ? KEEP_SHARE : START_SHARE) * tank && own + LANDING_MARGIN < MELEE_TAKEOVER * tank;
}

inline float Margin(float tank, float highestRaider) { return MELEE_TAKEOVER * tank - highestRaider; }

inline bool Thin(float margin) { return margin < SETTLED_MARGIN; }
}

#endif
