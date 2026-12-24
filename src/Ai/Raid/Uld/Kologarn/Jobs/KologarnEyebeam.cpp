/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "KologarnEyebeam.h"

#include <algorithm>
#include <list>
#include <utility>

#include "Creature.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Unit.h"

namespace UldKologarn
{
Unit* GetKologarnNearestEyebeam(Player* bot, float radius)
{
    if (!bot)
        return nullptr;

    Unit* best = nullptr;
    float bestDistance = radius;

    for (uint32 entry :
         {static_cast<uint32>(NPC_KOLOGARN_EYEBEAM_LEFT), static_cast<uint32>(NPC_KOLOGARN_EYEBEAM_RIGHT)})
    {
        std::list<Creature*> eyes;
        bot->GetCreatureListWithEntryInGrid(eyes, entry, radius);

        for (Creature* eye : eyes)
        {
            if (!eye->IsAlive())
                continue;

            float const distance = bot->GetExactDist2d(eye);
            if (distance > bestDistance)
                continue;

            best = eye;
            bestDistance = distance;
        }
    }

    return best;
}

Unit* GetKologarnEyebeamChasing(Player* bot)
{
    if (!bot)
        return nullptr;

    Unit* eye = GetKologarnNearestEyebeam(bot, ULDUAR_KOLOGARN_ROOM_SEARCH_RADIUS);
    return eye && eye->GetVictim() == bot ? eye : nullptr;
}

Position GetKologarnEyebeamEscapeStep(Player* bot, Unit* eye)
{
    float const step = ULDUAR_KOLOGARN_EYEBEAM_RUN_STEP;
    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    float const botZ = bot->GetPositionZ();

    float const lateralSign = botY >= (ULDUAR_KOLOGARN_WALKWAY_Y_MIN + ULDUAR_KOLOGARN_WALKWAY_Y_MAX) / 2.0f
                                  ? 1.0f
                                  : -1.0f;
    std::pair<float, float> const candidates[] = {
        {-step, 0.0f}, {0.0f, lateralSign * step}, {0.0f, -lateralSign * step}, {step, 0.0f}};

    Position best(botX, botY, ULDUAR_KOLOGARN_WALKWAY_Z, bot->GetOrientation());
    float bestGain = 0.0f;

    for (auto const& [dx, dy] : candidates)
    {
        float x = std::clamp(botX + dx, ULDUAR_KOLOGARN_WALKWAY_X_MIN, ULDUAR_KOLOGARN_WALKWAY_X_MAX);
        float y = std::clamp(botY + dy, ULDUAR_KOLOGARN_WALKWAY_Y_MIN, ULDUAR_KOLOGARN_WALKWAY_Y_MAX);
        float z = ULDUAR_KOLOGARN_WALKWAY_Z;

        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, botX, botY, botZ, x, y, z, false))
            continue;

        Position candidate(x, y, z, bot->GetOrientation());

        float const moved = candidate.GetExactDist2d(botX, botY);
        if (moved < ULDUAR_KOLOGARN_EYEBEAM_RADIUS)
            continue;

        float const gain = eye ? candidate.GetExactDist2d(eye) - bot->GetExactDist2d(eye) : moved;
        if (gain <= bestGain)
            continue;

        best = candidate;
        bestGain = gain;
    }

    return best;
}

bool IsKologarnEyebeamDue(PlayerbotAI* botAI, Player* bot)
{
    if (!KologarnEncounterActive(botAI) || !bot->IsAlive())
        return false;

    if (GetKologarnEyebeamChasing(bot))
        return true;

    return GetKologarnNearestEyebeam(bot, ULDUAR_KOLOGARN_EYEBEAM_REACT_RADIUS) != nullptr;
}
}
