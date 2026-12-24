/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaPools.h"

#include "Map.h"
#include "Player.h"
#include "Unit.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace UldAuriaya
{
bool FindAuriayaPoolEscape(Player* bot, Position const& center, std::vector<Unit*> const& pools, Position& out)
{
    struct Candidate
    {
        float x;
        float y;
        int inPool;
        int nearPool;
        float walk;
    };

    constexpr int directions = 8;
    constexpr float increment = 3.0f;

    std::vector<Candidate> candidates;
    auto const add = [&](float x, float y)
    {
        if (center.GetExactDist2d(x, y) > ULDUAR_AURIAYA_ESSENCE_LEASH)
            return;

        Candidate candidate{x, y, 0, 0, bot->GetExactDist2d(x, y)};
        for (Unit* pool : pools)
        {
            float const distance = pool->GetExactDist2d(x, y);
            if (distance < ULDUAR_AURIAYA_SEEPING_ESSENCE_RADIUS)
                ++candidate.inPool;

            if (distance < ULDUAR_AURIAYA_ESSENCE_CLEARANCE)
                ++candidate.nearPool;
        }

        candidates.push_back(candidate);
    };

    add(bot->GetPositionX(), bot->GetPositionY());
    add(center.GetPositionX(), center.GetPositionY());

    for (int i = 0; i < directions; ++i)
    {
        float const angle = (i * 2.0f * static_cast<float>(M_PI)) / directions;
        for (float distance = increment; distance <= ULDUAR_AURIAYA_ESSENCE_LEASH; distance += increment)
            add(bot->GetPositionX() + distance * std::cos(angle), bot->GetPositionY() + distance * std::sin(angle));
    }

    std::sort(candidates.begin(), candidates.end(),
              [](Candidate const& a, Candidate const& b)
              {
                  if (a.inPool != b.inPool)
                      return a.inPool < b.inPool;

                  if (a.nearPool != b.nearPool)
                      return a.nearPool < b.nearPool;

                  return a.walk < b.walk;
              });

    for (Candidate const& candidate : candidates)
    {
        if (candidate.walk < 0.5f)
        {
            out = bot->GetPosition();
            return true;
        }

        float x = candidate.x;
        float y = candidate.y;
        float z = bot->GetPositionZ();
        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), x, y, z))
            continue;

        if (std::hypot(x - candidate.x, y - candidate.y) > 1.0f)
            continue;

        out = Position(x, y, z);
        return true;
    }

    return false;
}
}
