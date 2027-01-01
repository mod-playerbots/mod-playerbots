/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_ULDYOGGSARONARMYTURN_H
#define PLAYERBOTS_RAID_ULDYOGGSARONARMYTURN_H

namespace YoggSaronArmyTurn
{
inline constexpr float LINE_PCT = 10.0f;
inline constexpr unsigned HOLDING_GHOULS = 3;
inline constexpr unsigned WANTED_MS = 10000;

struct Moment
{
    float yoggPct = 100.0f;
    bool deadly = false;
    bool areaTaunt = false;
    bool markWindow = false;
    bool channelling = false;
    unsigned ghouls = 0;
};

inline bool ArmyUp(Moment const& moment) { return moment.channelling || moment.ghouls >= HOLDING_GHOULS; }

inline bool Open(Moment const& moment)
{
    return moment.yoggPct < LINE_PCT && !moment.areaTaunt && !moment.markWindow && !ArmyUp(moment);
}

inline bool Due(Moment const& moment) { return moment.deadly && Open(moment); }
}

#endif
