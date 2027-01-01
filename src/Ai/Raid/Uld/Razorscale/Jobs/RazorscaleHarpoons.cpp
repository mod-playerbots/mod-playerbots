/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleHarpoons.h"
#include "CellImpl.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Playerbots.h"
#include <algorithm>

namespace UldRazorscale
{
namespace
{
constexpr uint32 HARPOONS[] = {GO_RAZORSCALE_HARPOON_1, GO_RAZORSCALE_HARPOON_2, GO_RAZORSCALE_HARPOON_3,
                               GO_RAZORSCALE_HARPOON_4};

bool IsReady(GameObject* harpoon)
{
    return harpoon && !harpoon->HasGameObjectFlag(GO_FLAG_NOT_SELECTABLE) &&
           harpoon->GetGoState() == GO_STATE_READY;
}

GameObject* ClosestReadyHarpoon(Player* bot)
{
    auto isHarpoon = [](GameObject* go) { return std::ranges::find(HARPOONS, go->GetEntry()) != std::end(HARPOONS); };
    std::vector<GameObject*> found;
    Acore::GameObjectListSearcher<decltype(isHarpoon)> searcher(bot, found, isHarpoon);
    Cell::VisitObjects(bot, searcher, HARPOON_SEARCH_RANGE);

    std::vector<GameObject*> nearestOfEach;
    for (uint32 entry : HARPOONS)
    {
        Acore::NearestGameObjectEntryInObjectRangeCheck nearest(*bot, entry, HARPOON_SEARCH_RANGE);
        GameObject* pick = nullptr;
        for (GameObject* go : found)
            if (nearest(go))
                pick = go;

        nearestOfEach.push_back(pick);
    }

    return Lowest(nearestOfEach, &IsReady, [bot](GameObject* harpoon) { return bot->GetDistance2d(harpoon); });
}

bool IsHarpoonCrew(Player* player) { return PlayerbotAI::IsRangedDps(player) && !PlayerbotAI::IsHeal(player); }
}

GameObject* HarpoonToFire(Player* bot)
{
    if (!ViewOf(bot).boss || !IsHarpoonCrew(bot))
        return nullptr;

    return Once(ViewOf(bot).harpoon, [bot] { return ClosestReadyHarpoon(bot); });
}

bool FireHarpoon(RazorscaleMove& act, Player* bot)
{
    GameObject* harpoon = HarpoonToFire(bot);
    if (!harpoon ||
        Lowest(
            Raiders(bot), [](Player* member) { return member->IsAlive() && IsHarpoonCrew(member); },
            [harpoon](Player* member) { return member->GetDistance2d(harpoon); }) != bot)
        return act.LetGo();

    if (bot->GetDistance(harpoon) > INTERACTION_DISTANCE - 1.0f)
        return act.MoveTo(bot->GetMapId(), harpoon->GetPositionX(), harpoon->GetPositionY(), harpoon->GetPositionZ());

    act.SetNextMovementDelay(1000);

    // direct Use on purpose, the core drops CMSG_GAMEOBJ_USE for this gun since its lock has a skill case
    if (bot->CanUseGameObjectNow())
        harpoon->Use(bot);

    WorldPacket reportPacket(CMSG_GAMEOBJ_REPORT_USE);
    reportPacket << harpoon->GetGUID();
    bot->GetSession()->HandleGameobjectReportUse(reportPacket);
    return true;
}
}
