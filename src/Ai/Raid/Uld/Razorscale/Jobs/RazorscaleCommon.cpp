/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleCommon.h"

#include "AiObjectContext.h"
#include "CellImpl.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"
#include "Unit.h"

#include <vector>

namespace UldRazorscale
{
Unit* RazorscaleBossHelper::GetBoss() const
{
    return _boss;
}

bool RazorscaleBossHelper::IsGroundPhaseFor(Unit* boss)
{
    return boss && boss->IsAlive() &&
           (boss->GetPositionZ() <= RAZORSCALE_FLYING_Z_THRESHOLD) &&
           (boss->GetHealthPct() < RAZORSCALE_PERMANENT_GROUND_HEALTH_PCT) &&
           !boss->HasAura(SPELL_STUN_AURA);
}

bool RazorscaleBossHelper::IsFlyingPhaseFor(Unit* boss)
{
    return boss && (!IsGroundPhaseFor(boss) || boss->GetPositionZ() >= RAZORSCALE_FLYING_Z_THRESHOLD);
}

bool RazorscaleBossHelper::IsGroundPhase() const
{
    return IsGroundPhaseFor(_boss);
}

bool RazorscaleBossHelper::IsFlyingPhase() const
{
    return IsFlyingPhaseFor(_boss);
}

std::vector<RazorscaleBossHelper::HarpoonData> const& RazorscaleBossHelper::GetHarpoonData()
{
    static const std::vector<HarpoonData> harpoonData =
    {
        { GO_RAZORSCALE_HARPOON_1 },
        { GO_RAZORSCALE_HARPOON_2 },
        { GO_RAZORSCALE_HARPOON_3 },
        { GO_RAZORSCALE_HARPOON_4 },
    };
    return harpoonData;
}

namespace
{

bool FreshThisTick(uint32& atMs)
{
    uint32 const now = getMSTime();
    if (atMs && atMs == now)
        return true;

    atMs = now;
    return false;
}

struct AnyRazorscaleHarpoonCheck
{
    bool operator()(GameObject* go) const
    {
        for (RazorscaleBossHelper::HarpoonData const& harpoon : RazorscaleBossHelper::GetHarpoonData())
            if (go->GetEntry() == harpoon.gameObjectEntry)
                return true;

        return false;
    }
};

}

Unit* RazorscaleScan::Boss()
{
    if (!FreshThisTick(bossAtMs))
    {
        Unit* found = botAI->GetAiObjectContext()->GetValue<Unit*>("find target", "razorscale")->Get();
        boss = found ? found->GetGUID() : ObjectGuid::Empty;
    }

    return boss.IsEmpty() ? nullptr : botAI->GetUnit(boss);
}

GuidVector const& RazorscaleScan::Hostiles()
{
    if (!FreshThisTick(hostilesAtMs))
        hostiles = botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest hostile npcs")->Get();

    return hostiles;
}

GuidVector const& RazorscaleScan::PossibleTargets()
{
    if (!FreshThisTick(targetsAtMs))
        targets = botAI->GetAiObjectContext()->GetValue<GuidVector>("possible targets no los")->Get();

    return targets;
}

std::array<ObjectGuid, RazorscaleBossHelper::HARPOON_ENTRY_COUNT> const& RazorscaleScan::NearestHarpoons()
{
    if (FreshThisTick(harpoonsAtMs))
        return harpoons;

    harpoons.fill(ObjectGuid::Empty);

    Player* bot = botAI->GetBot();
    if (!bot)
        return harpoons;

    AnyRazorscaleHarpoonCheck anyHarpoon;
    std::vector<GameObject*> found;
    Acore::GameObjectListSearcher<AnyRazorscaleHarpoonCheck> searcher(bot, found, anyHarpoon);
    Cell::VisitObjects(bot, searcher, RazorscaleBossHelper::HARPOON_SEARCH_RANGE);

    std::vector<RazorscaleBossHelper::HarpoonData> const& harpoonData = RazorscaleBossHelper::GetHarpoonData();
    for (std::size_t i = 0; i < harpoonData.size() && i < harpoons.size(); ++i)
    {
        Acore::NearestGameObjectEntryInObjectRangeCheck nearest(*bot, harpoonData[i].gameObjectEntry,
                                                                RazorscaleBossHelper::HARPOON_SEARCH_RANGE);
        GameObject* pick = nullptr;
        for (GameObject* go : found)
            if (nearest(go))
                pick = go;

        if (pick)
            harpoons[i] = pick->GetGUID();
    }

    return harpoons;
}

RazorscaleScan& GetRazorscaleScan(PlayerbotAI* botAI)
{
    return *botAI->GetAiObjectContext()->GetValue<RazorscaleScan*>("razorscale scan")->Get();
}
}
