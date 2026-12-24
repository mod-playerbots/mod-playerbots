/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleActions.h"
#include "UldSharedActions.h"

#include <CombatStrategy.h>
#include <FollowMasterStrategy.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "AiObjectContext.h"
#include "DBCEnums.h"
#include "GameObject.h"
#include "Group.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "ObjectGuid.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "Position.h"
#include "UldData.h"
#include "RazorscaleCommon.h"
#include "RazorscaleHarpoons.h"
#include "RazorscaleHazards.h"
#include "RazorscalePositions.h"
#include "RazorscaleTanks.h"
#include "RazorscaleTargets.h"
#include "UldScripts.h"
#include "EncounterHelpers.h"
#include "RtiValue.h"
#include "ScriptedCreature.h"
#include "ServerFacade.h"
#include "Timer.h"
#include "Unit.h"
#include "Vehicle.h"
#include <RtiTargetValue.h>
#include <TankAssistStrategy.h>

using namespace EncounterHelpers;
using namespace UldRazorscale;

RazorscaleAvoidDevouringFlameAction::FlameScan const& RazorscaleAvoidDevouringFlameAction::Scan()
{
    uint32 const now = getMSTime();
    if (now == _scan.atMs && _scan.atMs)
        return _scan;

    _scan = FlameScan();
    _scan.atMs = now;

    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss)
        return _scan;

    bool const airborne = boss->GetPositionZ() >= RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD;
    float const multiplier =
        (PlayerbotAI::IsMainTank(bot) && airborne) ? RazorscaleBossHelper::DEVOURING_FLAME_AIRBORNE_TANK_SCALE : 1.0f;
    _scan.clearRadius = RazorscaleBossHelper::DEVOURING_FLAME_CLEAR_RADIUS * multiplier;

    if (Unit* flame = RazorscaleBossHelper::FindDevouringFlameNear(botAI, _scan.clearRadius))
        _scan.flame = flame->GetGUID();

    return _scan;
}

bool RazorscaleAvoidDevouringFlameAction::StepClearOfFlames(Unit* flame, float clearRadius)
{
    float const step = std::max(clearRadius - bot->GetDistance2d(flame) + 1.0f, 1.0f);
    float const initAngle = flame->GetAngle(bot);

    std::vector<Position> flames;
    RazorscaleBossHelper::CollectDevouringFlames(bot, step + RazorscaleBossHelper::DEVOURING_FLAME_CLEAR_RADIUS,
                                                 flames);

    // Whole steps on purpose: summing M_PI/8 as a float overshoots M_PI/2 and drops the two widest bearings.
    constexpr int SWEEP_STEPS = 4;
    constexpr double SWEEP_STEP_ANGLE = M_PI / 8.0;
    for (int i = 0; i <= SWEEP_STEPS; ++i)
    {
        float const delta = static_cast<float>(i) * static_cast<float>(SWEEP_STEP_ANGLE);

        for (float sign : {1.0f, -1.0f})
        {
            if (i == 0 && sign < 0.0f)
                continue;

            float const angle = initAngle + sign * delta;
            float x = bot->GetPositionX() + std::cos(angle) * step;
            float y = bot->GetPositionY() + std::sin(angle) * step;
            float z = bot->GetPositionZ();

            if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                                bot->GetPositionZ(), x, y, z))
                continue;

            if (RazorscaleBossHelper::DevouringFlameBlocks(flames, x, y))
                continue;

            if (MoveTo(bot->GetMapId(), x, y, z, false, false, true, true, MovementPriority::MOVEMENT_COMBAT))
                return true;
        }
    }

    return MoveAway(flame, step);
}

bool RazorscaleAvoidDevouringFlameAction::Execute(Event /*event*/)
{
    FlameScan const& scan = Scan();

    Unit* flame = botAI->GetUnit(scan.flame);
    if (!flame)
        return false;

    return StepClearOfFlames(flame, scan.clearRadius);
}

bool RazorscaleAvoidDevouringFlameAction::isUseful()
{
    return !Scan().flame.IsEmpty();
}

bool RazorscaleAvoidSentinelAction::Execute(Event /*event*/)
{
    if (!PlayerbotAI::IsRanged(bot))
        return false;

    float const radius = RazorscaleBossHelper::SENTINEL_AVOID_RADIUS;
    // Copy on purpose: the loop runs on after MoveAway, and a scan refill would pull a reference out from under it.
    GuidVector const npcs = GetRazorscaleScan(botAI).Hostiles();

    bool movedAway = false;
    for (ObjectGuid const& npc : npcs)
    {
        Unit* unit = botAI->GetUnit(npc);
        if (unit && unit->GetEntry() == RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL &&
            bot->GetDistance2d(unit) < radius)
            movedAway = MoveAway(unit, radius) || movedAway;
    }

    return movedAway;
}

bool RazorscaleAvoidSentinelAction::isUseful()
{
    return IsRazorscaleSentinelTooClose(botAI, bot);
}

bool RazorscaleAvoidWhirlwindAction::Execute(Event /*event*/)
{
    if (PlayerbotAI::IsTank(bot))
        return false;

    float const radius = RazorscaleBossHelper::SENTINEL_AVOID_RADIUS;
    for (ObjectGuid const& npc : GetRazorscaleScan(botAI).Hostiles())
    {
        Unit* unit = botAI->GetUnit(npc);
        if (unit && unit->GetEntry() == RazorscaleBossHelper::UNIT_DARK_RUNE_SENTINEL &&
            bot->GetDistance2d(unit) < radius)
            return MoveAway(unit, radius);
    }

    return false;
}

bool RazorscaleAvoidWhirlwindAction::isUseful()
{
    return IsRazorscaleWhirlwindTooClose(botAI, bot);
}

bool RazorscaleIgnoreBossAction::isUseful()
{
    return IsRazorscaleArenaHoldDue(botAI, bot);
}

bool RazorscaleIgnoreBossAction::Execute(Event /*event*/)
{
    if (!bot)
        return false;

    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss)
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    float const returnRadius =
        RazorscaleBossHelper::RAZORSCALE_ARENA_RADIUS - RazorscaleBossHelper::RAZORSCALE_ARENA_RETURN_INSET;

    if (bot->GetDistance2d(RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_X,
                           RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_Y) >
        RazorscaleBossHelper::RAZORSCALE_ARENA_RADIUS + RazorscaleBossHelper::RAZORSCALE_ARENA_LEASH_MARGIN)
        return MoveInside(ULDUAR_MAP_ID, RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_X,
                          RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_Y, bot->GetPositionZ(), returnRadius,
                          MovementPriority::MOVEMENT_NORMAL);

    if (!PlayerbotAI::IsTank(bot))
        return false;

    ObjectGuid currentMoonTarget = group->GetTargetIcon(RtiTargetValue::moonIndex);
    if (currentMoonTarget == boss->GetGUID())
        return false;

    Unit* mainTankUnit = AI_VALUE(Unit*, "main tank");
    Player* mainTank = mainTankUnit ? mainTankUnit->ToPlayer() : nullptr;

    if (mainTank && !GET_PLAYERBOT_AI(mainTank))
    {
        for (int i = 0; i < RazorscaleBossHelper::RAZORSCALE_ASSIST_TANK_SLOTS; ++i)
        {
            if (PlayerbotAI::IsAssistTankOfIndex(bot, i) && GET_PLAYERBOT_AI(bot))
            {
                group->SetTargetIcon(RtiTargetValue::moonIndex, bot->GetGUID(), boss->GetGUID());
                SetNextMovementDelay(1000);
                break;
            }
        }
    }
    else if (mainTankUnit == bot)
    {
        group->SetTargetIcon(RtiTargetValue::moonIndex, bot->GetGUID(), boss->GetGUID());
        SetNextMovementDelay(1000);
    }

    return MoveInside(ULDUAR_MAP_ID, RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_X,
                      RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_Y, bot->GetPositionZ(), returnRadius,
                      MovementPriority::MOVEMENT_NORMAL);
}

bool RazorscaleGroundedAction::isUseful()
{
    return IsRazorscaleGroundedMoveDue(botAI, bot);
}

bool RazorscaleGroundedAction::Execute(Event /*event*/)
{
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss || !boss->IsAlive() || boss->GetPositionZ() > RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD)
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return false;

    Unit* mainTankUnit = AI_VALUE(Unit*, "main tank");
    Player* mainTank = mainTankUnit ? mainTankUnit->ToPlayer() : nullptr;

    if (mainTank && !GET_PLAYERBOT_AI(mainTank))
    {
        for (int i = 0; i < RazorscaleBossHelper::RAZORSCALE_ASSIST_TANK_SLOTS; ++i)
        {
            if (PlayerbotAI::IsAssistTankOfIndex(bot, i) && GET_PLAYERBOT_AI(bot))
            {
                ObjectGuid currentMoonTarget = group->GetTargetIcon(RtiTargetValue::moonIndex);

                if (currentMoonTarget == boss->GetGUID())
                {
                    group->SetTargetIcon(RtiTargetValue::moonIndex, bot->GetGUID(), ObjectGuid::Empty);
                    SetNextMovementDelay(1000);
                    return true;
                }
            }
        }
    }
    else if (PlayerbotAI::IsMainTank(bot))
    {
        ObjectGuid currentMoonTarget = group->GetTargetIcon(RtiTargetValue::moonIndex);

        if (currentMoonTarget == boss->GetGUID())
        {
            group->SetTargetIcon(RtiTargetValue::moonIndex, bot->GetGUID(), ObjectGuid::Empty);
            SetNextMovementDelay(1000);
            return true;
        }
    }

    if (mainTank && (PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsMainTank(bot)))
    {
        constexpr float followDistance = 2.0f;
        return MoveNear(mainTank, followDistance, MovementPriority::MOVEMENT_COMBAT);
    }

    if (PlayerbotAI::IsRanged(bot))
    {
        bool const firstLanding = IsRazorscaleAtFirstLanding(boss);
        float const centreX = RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_X;
        float const centreY =
            firstLanding ? RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_Y -
                               RazorscaleBossHelper::RAZORSCALE_FIRST_LANDING_STACK_OFFSET_Y
                         : RazorscaleBossHelper::RAZORSCALE_ARENA_CENTER_Y;
        float const radius = firstLanding ? RazorscaleBossHelper::RAZORSCALE_FIRST_LANDING_STACK_RADIUS
                                          : RazorscaleBossHelper::RAZORSCALE_RANGED_STACK_RADIUS;

        if (bot->GetDistance2d(centreX, centreY) <= radius)
            return false;

        Position spot;
        if (!GetRazorscaleRangedStackSpot(bot, centreX, centreY, radius, spot))
            return false;

        return MoveTo(ULDUAR_MAP_ID, spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(), false, false,
                      false, false, MovementPriority::MOVEMENT_COMBAT);
    }

    return false;
}

bool RazorscaleHarpoonAction::Execute(Event /*event*/)
{
    if (!bot)
        return false;

    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    GameObject* closestHarpoon = GetRazorscaleClosestReadyHarpoon(botAI);
    if (!closestHarpoon)
        return false;

    Player* closestRangedDPS = nullptr;
    float minDistance = std::numeric_limits<float>::max();
    GuidVector groupBots = AI_VALUE(GuidVector, "group members");

    for (ObjectGuid const& guid : groupBots)
    {
        Player* member = ObjectAccessor::FindPlayer(guid);
        if (member && member->IsAlive() && IsRazorscaleHarpoonCrew(member))
        {
            float distance = member->GetDistance2d(closestHarpoon);
            if (distance < minDistance)
            {
                minDistance = distance;
                closestRangedDPS = member;
            }
        }
    }

    if (closestRangedDPS != bot)
        return false;

    float botDist = bot->GetDistance(closestHarpoon);
    if (botDist > INTERACTION_DISTANCE - 1.0f)
        return MoveTo(bot->GetMapId(), closestHarpoon->GetPositionX(), closestHarpoon->GetPositionY(),
                      closestHarpoon->GetPositionZ());

    SetNextMovementDelay(1000);

    // direct Use on purpose, the core drops CMSG_GAMEOBJ_USE for this gun since its lock has a skill case
    if (bot->CanUseGameObjectNow())
        closestHarpoon->Use(bot);

    {
        WorldPacket reportPacket(CMSG_GAMEOBJ_REPORT_USE);
        reportPacket << closestHarpoon->GetGUID();
        bot->GetSession()->HandleGameobjectReportUse(reportPacket);
    }

    return true;
}

bool RazorscaleHarpoonAction::isUseful()
{
    return IsRazorscaleHarpoonDue(botAI, bot);
}

bool RazorscaleFuseArmorAction::isUseful()
{
    return IsRazorscaleFuseArmorSwapUseful(bot);
}

bool RazorscaleFuseArmorAction::Execute(Event /*event*/)
{
    RazorscaleBossHelper bossHelper(botAI);
    bossHelper.AssignRolesBasedOnHealth();
    return true;
}

bool RazorscaleKillTargetAction::isUseful()
{
    RazorscaleKillTargetTrigger razorscaleKillTargetTrigger(botAI);
    return razorscaleKillTargetTrigger.IsActive();
}

bool RazorscaleKillTargetAction::Execute(Event /*event*/)
{
    Unit* target = GetRazorscaleKillTarget(botAI);
    if (!target)
        return false;

    MarkTargetWithSkull(bot, target);
    SetRtiTarget(botAI, "skull", target);
    return true;
}

bool RazorscalePetControlAction::isUseful()
{
    RazorscalePetControlTrigger razorscalePetControlTrigger(botAI);
    return razorscalePetControlTrigger.IsActive();
}

bool RazorscalePetControlAction::Execute(Event /*event*/)
{
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    if (boss->GetPositionZ() >= RazorscaleBossHelper::RAZORSCALE_FLYING_Z_THRESHOLD)
    {
        if (Unit* add = GetRazorscaleAddKillTarget(botAI))
            CommandPetAttack(botAI, add);
        else
            StopPet(botAI);
    }
    else
    {
        CommandPetAttack(botAI, boss);
    }

    return false;
}

bool RazorscaleFlameBreathAction::isUseful()
{
    RazorscaleFlameBreathTrigger razorscaleFlameBreathTrigger(botAI);
    return razorscaleFlameBreathTrigger.IsActive();
}

bool RazorscaleFlameBreathAction::Execute(Event /*event*/)
{
    Unit* boss = GetRazorscaleScan(botAI).Boss();
    if (!boss || !boss->IsAlive())
        return false;

    Position const dest = GetPositionOutsideFrontalCone(bot, boss, RazorscaleBossHelper::FLAME_BREATH_CONE);
    return MoveTo(boss->GetMapId(), dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), false, false, false,
                  true, MovementPriority::MOVEMENT_COMBAT);
}
