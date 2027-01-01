/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_ULDYOGGSARONSHOUTTURN_H
#define PLAYERBOTS_RAID_ULDYOGGSARONSHOUTTURN_H

namespace YoggSaronShoutTurn
{
inline constexpr float LOW_PCT = 25.0f;
inline constexpr unsigned STAGE_WEIGHT = 450;
inline constexpr unsigned LOW_WEIGHT = 500;
inline constexpr unsigned DEADLY_WEIGHT = 600;
inline constexpr unsigned COVER_LEFT_MS = 4000;
inline constexpr unsigned RUN_MS = 6000;
inline constexpr unsigned CHAIN_LEAD_MS = 1500;
inline constexpr unsigned HANDOFF_MS = 250;

struct Pile
{
    float healthPct = 100.0f;
    unsigned weight = 0;
    unsigned coverMs = 0;
    bool underLine = false;
};

inline bool Deadly(Pile const& pile)
{
    if (pile.healthPct < LOW_PCT && pile.weight >= LOW_WEIGHT)
        return true;

    return pile.underLine && pile.weight >= DEADLY_WEIGHT && pile.coverMs <= COVER_LEFT_MS;
}

inline bool Soon(Pile const& pile) { return pile.weight >= STAGE_WEIGHT || Deadly(pile); }

enum class Step : unsigned char
{
    None,
    Stage,
    Cover,
    Shout
};

struct Moment
{
    bool soon = false;
    bool deadly = false;
    unsigned protectedMs = 0;
    unsigned runningMs = 0;
};

inline Step StepOf(Moment const& moment)
{
    if (moment.protectedMs)
    {
        if (moment.protectedMs < RUN_MS)
            return Step::None;

        return moment.runningMs > HANDOFF_MS ? Step::Cover : Step::Shout;
    }

    if (moment.deadly && moment.runningMs <= CHAIN_LEAD_MS)
        return Step::Cover;

    return moment.soon || moment.runningMs ? Step::Stage : Step::None;
}
}

#endif
