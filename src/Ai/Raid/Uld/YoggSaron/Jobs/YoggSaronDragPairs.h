/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_RAID_ULDYOGGSARONDRAGPAIRS_H
#define PLAYERBOTS_RAID_ULDYOGGSARONDRAGPAIRS_H

#include <cstddef>
#include <vector>

namespace YoggSaronDragPairs
{
inline constexpr std::size_t NOBODY = static_cast<std::size_t>(-1);

struct Dragger
{
    bool tank = false;
    bool covered = false;
    bool hunter = false;
    bool paladin = false;
};

inline unsigned Rank(Dragger const& dragger, bool inShot)
{
    if (dragger.tank)
        return 0;

    if (!dragger.covered)
        return dragger.hunter && !inShot ? 6 : 5;

    if (dragger.hunter)
        return inShot ? 1 : 4;

    return dragger.paladin ? 2 : 3;
}

inline std::vector<std::size_t> Pair(std::vector<std::vector<unsigned>> const& ranksByMark)
{
    std::vector<std::size_t> pairs;
    std::vector<bool> taken;
    for (std::vector<unsigned> const& ranks : ranksByMark)
    {
        taken.resize(ranks.size());
        std::size_t best = NOBODY;
        for (std::size_t dragger = 0; dragger < ranks.size(); ++dragger)
            if (!taken[dragger] && (best == NOBODY || ranks[dragger] < ranks[best]))
                best = dragger;

        if (best != NOBODY)
            taken[best] = true;

        pairs.push_back(best);
    }

    return pairs;
}
}

#endif
