/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleHarpoons.h"

#include "GameObject.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RazorscaleCommon.h"

#include <limits>

namespace UldRazorscale
{
bool RazorscaleBossHelper::IsHarpoonReady(GameObject* harpoonGO)
{
    if (!harpoonGO)
        return false;

    if (harpoonGO->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE))
        return false;

    return harpoonGO->GetGoState() == GO_STATE_READY;
}

GameObject* RazorscaleBossHelper::FindNearestHarpoon(float x, float y, float z) const
{
    GameObject* nearestHarpoon = nullptr;
    float minDistanceSq = std::numeric_limits<float>::max();

    for (auto const& harpoon : GetHarpoonData())
    {
        if (GameObject* harpoonGO = bot->FindNearestGameObject(harpoon.gameObjectEntry, HARPOON_SEARCH_RANGE))
        {
            float dx = harpoonGO->GetPositionX() - x;
            float dy = harpoonGO->GetPositionY() - y;
            float dz = harpoonGO->GetPositionZ() - z;
            float distanceSq = dx * dx + dy * dy + dz * dz;

            if (distanceSq < minDistanceSq)
            {
                minDistanceSq = distanceSq;
                nearestHarpoon = harpoonGO;
            }
        }
    }

    return nearestHarpoon;
}

bool IsRazorscaleHarpoonCrew(Player* bot)
{
    return PlayerbotAI::IsRanged(bot) && PlayerbotAI::IsDps(bot) && !PlayerbotAI::IsHeal(bot);
}

GameObject* GetRazorscaleClosestReadyHarpoon(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();

    GameObject* closest = nullptr;
    float minDistance = std::numeric_limits<float>::max();

    for (ObjectGuid const& guid : GetRazorscaleScan(botAI).NearestHarpoons())
    {
        if (guid.IsEmpty())
            continue;

        GameObject* harpoon = ObjectAccessor::GetGameObject(*bot, guid);
        if (!harpoon || !RazorscaleBossHelper::IsHarpoonReady(harpoon))
            continue;

        float const distance = bot->GetDistance2d(harpoon);
        if (distance < minDistance)
        {
            minDistance = distance;
            closest = harpoon;
        }
    }

    return closest;
}

bool IsRazorscaleHarpoonDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (!IsRazorscaleHarpoonCrew(bot))
        return false;

    return GetRazorscaleClosestReadyHarpoon(botAI) != nullptr;
}
}
