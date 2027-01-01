/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_ULDYOGGSARONGAZETURN_H
#define PLAYERBOTS_RAID_ULDYOGGSARONGAZETURN_H

#include <optional>

namespace YoggSaronGazeTurn
{
inline constexpr unsigned SHORT_SANITY = 17;
inline constexpr unsigned SOONEST_MS = 13000;
inline constexpr unsigned FIRST_MS = 6000;

struct Clock
{
    bool up = false;
    std::optional<unsigned> sinceLastMs;
    unsigned sincePhaseMs = 0;
};

inline bool Due(Clock const& clock)
{
    if (clock.up)
        return true;

    return clock.sinceLastMs ? *clock.sinceLastMs >= SOONEST_MS : clock.sincePhaseMs >= FIRST_MS;
}

inline bool Early(unsigned sanity, bool wellUp, Clock const& clock)
{
    return sanity && sanity < SHORT_SANITY && !wellUp && Due(clock);
}
}

#endif
