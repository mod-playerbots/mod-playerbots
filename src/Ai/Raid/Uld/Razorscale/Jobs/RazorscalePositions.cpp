/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscalePositions.h"

#include "AiObjectContext.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RazorscaleCommon.h"
#include "RtiTargetValue.h"

#include <algorithm>
#include <cmath>
#include <list>
#include <vector>

using namespace EncounterHelpers;

namespace UldRazorscale
{
bool IsRazorscaleAtFirstLanding(Unit* boss)
{
    return std::fabs(boss->GetPositionX() - RazorscaleBossHelper::RAZORSCALE_FIRST_LANDING_X) <
               RazorscaleBossHelper::RAZORSCALE_FIRST_LANDING_TOLERANCE &&
           std::fabs(boss->GetPositionY() - RazorscaleBossHelper::RAZORSCALE_FIRST_LANDING_Y) <
               RazorscaleBossHelper::RAZORSCALE_FIRST_LANDING_TOLERANCE &&
           std::fabs(boss->GetPositionZ() - RazorscaleBossHelper::RAZORSCALE_FIRST_LANDING_Z) <
               RazorscaleBossHelper::RAZORSCALE_FIRST_LANDING_Z_TOLERANCE;
}

namespace
{

float RazorscaleStackSlotAngle(Player* bot)
{
    Group* group = bot->GetGroup();
    uint32 const members = group ? group->GetMembersCount() : 0;
    if (!members)
        return 0.0f;

    uint32 index = 0;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next(), ++index)
        if (ref->GetSource() == bot)
            return 2.0f * static_cast<float>(M_PI) * static_cast<float>(index) / static_cast<float>(members);

    return 0.0f;
}

}

bool GetRazorscaleRangedStackSpot(Player* bot, float x, float y, float radius, Position& spot)
{
    using Helper = RazorscaleBossHelper;

    std::list<Creature*> found;
    bot->GetCreatureListWithEntryInGrid(found, Helper::UNIT_DEVOURING_FLAME,
                                        bot->GetExactDist2d(x, y) + radius + Helper::DEVOURING_FLAME_CLEAR_RADIUS +
                                            Helper::DEVOURING_FLAME_STAND_MARGIN);

    std::vector<HazardCircle> flames;
    for (Creature* flame : found)
    {
        if (!flame || !flame->IsAlive())
            continue;

        flames.emplace_back(flame->GetPosition(), Helper::DEVOURING_FLAME_CLEAR_RADIUS + bot->GetObjectSize() +
                                                      flame->GetObjectSize());
    }

    Position const from = bot->GetPosition();
    float const slot = RazorscaleStackSlotAngle(bot);

    constexpr int TURN_STEPS = 6;
    constexpr float TURN_STEP = static_cast<float>(M_PI) / 12.0f;
    for (int i = 0; i <= TURN_STEPS; ++i)
    {
        for (float sign : {1.0f, -1.0f})
        {
            if (i == 0 && sign < 0.0f)
                continue;

            float const angle = slot + sign * static_cast<float>(i) * TURN_STEP;
            Position const candidate(x + std::cos(angle) * radius, y + std::sin(angle) * radius, bot->GetPositionZ());

            bool const fouled = std::any_of(flames.begin(), flames.end(),
                [&](HazardCircle const& flame)
                {
                    return candidate.GetExactDist2d(flame.first.GetPositionX(), flame.first.GetPositionY()) <
                               flame.second + Helper::DEVOURING_FLAME_STAND_MARGIN ||
                           SegmentCrossesCircle(from, candidate, flame);
                });

            if (!fouled)
            {
                spot = candidate;
                return true;
            }
        }
    }

    return false;
}

bool IsRazorscaleFlyingAlone(PlayerbotAI* botAI)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss)
        return false;

    if (boss->GetPositionZ() < RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD)
        return false;

    GuidVector attackers = context->GetValue<GuidVector>("attackers")->Get();
    if (attackers.empty())
        return true;

    std::vector<Unit*> dark_rune_adds;

    for (ObjectGuid const& guid : attackers)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit)
            continue;

        uint32 entry = unit->GetEntry();

        if (entry == RazorscaleBossHelper::UNIT_DARK_RUNE_WATCHER ||
            entry == RazorscaleBossHelper::UNIT_DARK_RUNE_GUARDIAN ||
            entry == RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL)
            dark_rune_adds.push_back(unit);
    }

    return dark_rune_adds.empty();
}

bool IsRazorscaleLanded(PlayerbotAI* botAI)
{
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss)
        return false;

    return boss->GetPositionZ() < RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD;
}

bool IsRazorscaleArenaHoldDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss)
        return false;

    if (boss->GetPositionZ() >= RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD)
    {
        if (bot->GetDistance2d(RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_X,
                               RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_Y) >
            RazorscaleBossHelper::RAZORSCALE_ARENA_RADIUS + RazorscaleBossHelper::RAZORSCALE_ARENA_LEASH_MARGIN)
            return true;

        if (!PlayerbotAI::IsTank(bot))
            return false;

        Group* group = bot->GetGroup();
        if (!group)
            return false;

        ObjectGuid currentMoonTarget = group->GetTargetIcon(RtiTargetValue::moonIndex);
        if (currentMoonTarget == boss->GetGUID())
            return false;

        Unit* mainTankUnit = AI_VALUE(Unit*, "main tank");
        Player* mainTank = mainTankUnit ? mainTankUnit->ToPlayer() : nullptr;

        if (mainTankUnit == bot)
            return true;

        if (mainTank && !GET_PLAYERBOT_AI(mainTank))
        {
            for (int i = 0; i < RazorscaleBossHelper::RAZORSCALE_ASSIST_TANK_SLOTS; ++i)
                if (PlayerbotAI::IsAssistTankOfIndex(bot, i) && GET_PLAYERBOT_AI(bot))
                    return true;
        }
    }

    return false;
}

bool IsRazorscaleGroundedMoveDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss || !boss->IsAlive() || boss->GetPositionZ() > RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD)
        return false;

    if (PlayerbotAI::IsMainTank(bot))
    {
        Group* group = bot->GetGroup();
        if (!group)
            return false;

        ObjectGuid currentMoonTarget = group->GetTargetIcon(RtiTargetValue::moonIndex);

        return currentMoonTarget == boss->GetGUID();
    }

    if (PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsMainTank(bot))
    {
        Group* group = bot->GetGroup();
        if (!group)
            return false;

        Player* mainTank = nullptr;
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && PlayerbotAI::IsMainTank(member))
            {
                mainTank = member;
                break;
            }
        }

        if (mainTank)
        {
            constexpr float maxDistance = 2.0f;
            float distanceToMainTank = bot->GetDistance2d(mainTank);
            return (distanceToMainTank > maxDistance);
        }
    }

    if (PlayerbotAI::IsMelee(bot))
        return false;

    if (PlayerbotAI::IsRanged(bot))
    {
        constexpr float initialLandingRadius = 14.0f;

        if (IsRazorscaleAtFirstLanding(boss))
        {
            float adjustedCenterX = RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_X;
            float adjustedCenterY = RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_Y -
                                    RazorscaleBossHelper::RAZORSCALE_FIRST_LANDING_STACK_OFFSET_Y;

            float distanceToAdjustedCenter = bot->GetDistance2d(adjustedCenterX, adjustedCenterY);
            return distanceToAdjustedCenter > initialLandingRadius;
        }

        float distanceToCenter = bot->GetDistance2d(RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_X,
                                                    RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_Y);
        return distanceToCenter > RazorscaleBossHelper::RAZORSCALE_RANGED_STACK_RADIUS;
    }

    return false;
}
}
