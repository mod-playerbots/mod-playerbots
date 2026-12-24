/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_ULDYOGGSARONSAVETURN_H
#define PLAYERBOTS_RAID_ULDYOGGSARONSAVETURN_H

#include <algorithm>

namespace YoggSaronSaveTurn
{
inline constexpr float LOW_PCT = 25.0f;
inline constexpr float HEALED_EXTERNAL_PCT = 50.0f;
inline constexpr unsigned FULL_GUARDIANS = 2;
inline constexpr unsigned HEALED_GUARDIANS = 2;
inline constexpr unsigned OWN_LEAD_MS = 500;
inline constexpr unsigned EXTERNAL_LEAD_MS = 1500;
inline constexpr unsigned OWN_GRACE_MS = 2000;

enum class Need : unsigned char
{
    None,
    Healed,
    Line,
    Low
};

struct Pile
{
    float healthPct = 100.0f;
    unsigned guardians = 0;
    unsigned full = 0;
    unsigned healed = 0;
    bool underLine = false;
};

struct Cover
{
    unsigned ownMs = 0;
    unsigned externalMs = 0;
    bool ownReady = false;
    unsigned bareMs = 0;
};

inline Need NeedOf(Pile const& pile)
{
    if (pile.guardians && pile.healthPct < LOW_PCT)
        return Need::Low;

    if (pile.underLine && pile.full >= FULL_GUARDIANS)
        return Need::Line;

    return pile.healed >= HEALED_GUARDIANS ? Need::Healed : Need::None;
}

inline unsigned RunningMs(Cover const& cover) { return std::max(cover.ownMs, cover.externalMs); }

inline bool OwnDue(Need need, Cover const& cover)
{
    if (need == Need::Low)
        return !cover.ownMs;

    return need == Need::Line && RunningMs(cover) <= OWN_LEAD_MS;
}

inline bool ExternalDue(Need need, Cover const& cover, float healthPct)
{
    if (need == Need::Low)
        return !cover.externalMs;

    if (need == Need::None || (need == Need::Healed && healthPct >= HEALED_EXTERNAL_PCT))
        return false;

    return RunningMs(cover) <= EXTERNAL_LEAD_MS && (!cover.ownReady || cover.bareMs >= OWN_GRACE_MS);
}

inline bool ButtonsHeld(Pile const& pile, Cover const& cover)
{
    if ((pile.guardians && pile.healthPct < LOW_PCT) || pile.healed >= HEALED_GUARDIANS)
        return false;

    return !pile.underLine || RunningMs(cover) > 0;
}
}

#endif
