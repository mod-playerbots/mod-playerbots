/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronSpacing.h"
#include "EncounterHelpers.h"
#include "Playerbots.h"
#include "YoggSaronNova.h"
#include "YoggSaronPortals.h"
#include "YoggSaronSara.h"
#include "YoggSaronSkulls.h"
#include "YoggSaronState.h"
#include "YoggSaronTentacles.h"
#include <algorithm>
#include <cmath>
#include <functional>

using namespace EncounterHelpers;

namespace UldYoggSaron
{
namespace
{
using Circles = std::vector<HazardCircle>;
using Allows = std::function<bool(float, float)>;

struct Hazards
{
    float searchRadius;
    float maxFromMiddle = ULDUAR_YOGG_SARON_SPACING_MAX_FROM_MIDDLE;
    Position middle = ULDUAR_YOGG_SARON_MIDDLE;
    float margin = 0.0f;

    Circles circles = {};
    Circles fallback = {};
    Allows clear = {};
    Allows fallbackClear = {};
    Allows preferred = {};
    Allows routeOpen = {};
    Allows heldRouteOpen = {};
    bool cutsWalk = false;
};

bool Agrees(Allows const& allows, float x, float y) { return !allows || allows(x, y); }

bool ClearAt(Hazards const& set, Position const& spot)
{
    return std::ranges::none_of(set.circles, [&](HazardCircle const& circle)
                                { return circle.first.GetExactDist2d(spot) < circle.second; }) &&
           Agrees(set.clear, spot.GetPositionX(), spot.GetPositionY());
}

Position NearestClear(Player* bot, Hazards const& set)
{
    HazardSweepCache known;
    auto const fits = [&](Allows const& clear, Allows const& preferred, float x, float y)
    {
        return set.middle.GetExactDist2d(x, y) <= set.maxFromMiddle && Agrees(preferred, x, y) &&
               Agrees(clear, x, y) && Agrees(set.routeOpen, x, y);
    };
    auto const search = [&](Circles const& circles, Allows const& clear, Allows const& preferred, float radius)
    {
        return FindNearestPositionClearOfHazards(
            bot, circles, radius, ULDUAR_YOGG_SARON_SWEEP_STEP, ULDUAR_YOGG_SARON_SWEEP_ANGLE_STEP, &set.middle,
            [&](float x, float y) { return fits(clear, preferred, x, y); }, &known);
    };
    auto const clearOfAll = [&](Allows const& preferred)
    {
        Position const edge = search(set.circles, set.clear, preferred, set.searchRadius);
        if (set.margin <= 0.0f || edge == Position())
            return edge;

        Circles wide = set.circles;
        for (HazardCircle& circle : wide)
            circle.second += set.margin;

        float const farthest = bot->GetExactDist2d(edge) + ULDUAR_YOGG_SARON_P1_DODGE_MARGIN_WALK;
        Position const roomy = search(wide, set.clear, preferred, std::min(farthest, set.searchRadius));
        return roomy == Position() ? edge : roomy;
    };

    Position safe;
    if (set.preferred)
    {
        float const bearing = set.middle.GetAngle(bot);
        float const inside = ULDUAR_YOGG_SARON_P1_CLOUD_FREE_RADIUS * 0.75f;
        Position const core(set.middle.GetPositionX() + std::cos(bearing) * inside,
                            set.middle.GetPositionY() + std::sin(bearing) * inside, bot->GetPositionZ());
        if (fits(set.clear, set.preferred, core.GetPositionX(), core.GetPositionY()) && ClearAt(set, core))
            return core;

        safe = clearOfAll(set.preferred);
    }

    if (safe == Position())
        safe = clearOfAll({});

    return safe == Position() ? search(set.fallback, set.fallbackClear, {}, set.searchRadius) : safe;
}

bool StepClear(YoggSaronWalker& legs, Player* bot, Hazards const& set, YoggSaronMine::DodgeSpot& held)
{
    uint32 const now = getMSTime();
    if (held.ms && getMSTimeDiff(held.ms, now) < ULDUAR_YOGG_SARON_SPACING_HOLD_MS && ClearAt(set, held.spot) &&
        !bot->IsMovementPreventedByCasting() && bot->GetExactDist2d(held.spot) > CONTACT_DISTANCE &&
        Agrees(set.heldRouteOpen, held.spot.GetPositionX(), held.spot.GetPositionY()))
        return true;

    held.ms = 0;
    if (ClearAt(set, bot->GetPosition()))
        return false;

    Position const safe = NearestClear(bot, set);
    if (safe == Position())
        return false;

    if (set.cutsWalk)
        BookedWalk(bot).clear();

    if (!legs.GoTo(safe))
        return false;

    held = {safe, now};
    return true;
}

bool StandsBack(Player* bot)
{
    return PlayerbotAI::IsRanged(bot) || PlayerbotAI::IsHeal(bot) || YoggSaronNovaFrail(bot);
}

float ReachOf(Player* bot)
{
    return PlayerbotAI::IsMelee(bot) ? sPlayerbotAIConfig.MeleeDistance : sPlayerbotAIConfig.SpellDistance;
}

bool CloudNear(Player* bot)
{
    constexpr float radius = ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS;
    bool const stationed = StandsBack(bot);
    return std::ranges::any_of(LivingAround(bot, {NPC_OMINOUS_CLOUD}, radius),
                               [&](Creature* cloud)
                               {
                                   return bot->IsWithinDist(cloud, radius) &&
                                          !(stationed && cloud->GetExactDist2d(ULDUAR_YOGG_SARON_P1_RANGED_SPOT) <=
                                                             ULDUAR_YOGG_SARON_P1_STATION_CLOUD_RADIUS);
                               });
}

void AddNovas(Player* bot, Hazards& set)
{
    for (Unit* guardian : GetYoggSaronNovaThreats(bot, set.searchRadius + ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS))
        set.fallback.emplace_back(guardian->GetPosition(), ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS);

    set.circles.insert(set.circles.end(), set.fallback.begin(), set.fallback.end());
}

void PreferPhase1Melee(Player* bot, Hazards& set)
{
    if (!PlayerbotAI::IsMelee(bot) || YoggSaronNovaFrail(bot))
        return;

    bool const novas = !set.fallback.empty();
    Unit* target = novas ? nullptr : CurrentTargetOf(bot);
    if (target && YoggSaronGuardianOnTheStack(target))
    {
        set.clear = [at = target->GetPosition()](float x, float y)
        { return at.GetExactDist2d(x, y) <= sPlayerbotAIConfig.MeleeDistance; };
        set.fallback = set.circles;
    }

    if (!PlayerbotAI::IsHeal(bot))
        set.preferred = [novas](float x, float y)
        {
            float const fromMiddle = ULDUAR_YOGG_SARON_MIDDLE.GetExactDist2d(x, y);
            return novas ? std::abs(fromMiddle - ULDUAR_YOGG_SARON_P1_RANGED_STATION_RADIUS) <=
                               ULDUAR_YOGG_SARON_P1_RANGED_BAND_TOLERANCE
                         : fromMiddle <= ULDUAR_YOGG_SARON_P1_CLOUD_FREE_RADIUS;
        };
}

void KeepPhase1Lines(Player* bot, Hazards& set)
{
    if (StandsBack(bot) || YoggSaronHandoverBackLine(bot))
        set.clear = set.fallbackClear = [](float x, float y)
        { return ULDUAR_YOGG_SARON_MIDDLE.GetExactDist2d(x, y) >= ULDUAR_YOGG_SARON_P1_BACK_LINE_INNER_EDGE; };
    else if ((PlayerbotAI::IsTank(bot) || YoggSaronHandoverChased(bot)) && YoggSaronHandoverState(bot).active)
        set.clear = set.fallbackClear = [](float x, float y)
        {
            return ULDUAR_YOGG_SARON_P1_RANGED_SPOT.GetExactDist2d(x, y) >=
                   ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS + ULDUAR_YOGG_SARON_P1_RANGED_STACK_RADIUS;
        };
}

void AddRays(Player* bot, Hazards& set, std::vector<YoggSaronRayLeg::Leg> const& legs)
{
    std::vector<Position> rays;
    for (YoggSaronRayLeg::Leg const& leg : legs)
    {
        rays.emplace_back(leg.fromX, leg.fromY, bot->GetPositionZ());
        set.circles.emplace_back(rays.back(), ULDUAR_YOGG_SARON_DEATH_RAY_DODGE_CLEAR_RADIUS);
        set.cutsWalk = set.cutsWalk || YoggSaronRayLeg::Threatens(leg, bot->GetPositionX(), bot->GetPositionY(),
                                                                  ULDUAR_YOGG_SARON_DEATH_RAY_DODGE_CLEAR_RADIUS,
                                                                  ULDUAR_YOGG_SARON_DEATH_RAY_LEG_CLEAR_RADIUS);
    }

    set.heldRouteOpen = [bot, rays](float x, float y) { return YoggSaronRouteClearOfDeathRays(bot, rays, x, y); };
    set.routeOpen = [bot, offRays = set.heldRouteOpen](float x, float y)
    { return YoggSaronRouteClearOfBody(bot, x, y) && offRays(x, y); };
}

void PreferPhase2Spot(Player* bot, Hazards& set)
{
    std::optional<Position> spot = OnPlatformLevel(bot) ? YoggSaronPortalWalkSpot(bot) : std::nullopt;
    float const reach =
        spot ? std::max(bot->GetExactDist2d(*spot), ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS) : ReachOf(bot);
    if (Unit* target = spot ? nullptr : CurrentTargetOf(bot); target && target->IsAlive())
        spot = target->GetPosition();

    if (spot)
        set.preferred = [at = *spot, reach](float x, float y) { return at.GetExactDist2d(x, y) <= reach; };
}
}

bool Phase1HazardNear(Player* bot)
{
    if (!AiOf(bot)->CanMove() || !YoggSaronInPhase1Room(bot) || !YoggSaronInPhase1(bot))
        return false;

    return (YoggSaronCloudsCanWake(bot) && CloudNear(bot)) ||
           !GetYoggSaronNovaThreats(bot, ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS).empty();
}

bool DodgePhase1Hazards(YoggSaronWalker& legs, Player* bot)
{
    Hazards set{ULDUAR_YOGG_SARON_SPACING_SEARCH_RADIUS};
    set.margin = ULDUAR_YOGG_SARON_P1_DODGE_MARGIN;
    std::vector<Position> clouds;
    if (YoggSaronCloudsCanWake(bot))
        for (Creature* cloud :
             LivingAround(bot, {NPC_OMINOUS_CLOUD}, set.searchRadius + ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS))
        {
            clouds.push_back(cloud->GetPosition());
            set.circles.emplace_back(cloud->GetPosition(), ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS);
            set.circles.emplace_back(YoggSaronCloudLead(cloud), ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS);
        }

    AddNovas(bot, set);
    if (set.circles.empty())
        return false;

    bool const inNova = std::ranges::any_of(set.fallback, [bot](HazardCircle const& nova)
                                            { return nova.first.GetExactDist2d(bot) < nova.second; });
    set.routeOpen = [bot, clouds, inNova](float x, float y)
    { return YoggSaronRouteClearOfClouds(bot, clouds, x, y, inNova); };
    PreferPhase1Melee(bot, set);
    KeepPhase1Lines(bot, set);
    return StepClear(legs, bot, set, Mine(bot).phase1Dodge);
}

bool Phase2HazardNear(Player* bot)
{
    if (!AiOf(bot)->CanMove() || !YoggSaronPastPhase1(bot))
        return false;

    if (YoggSaronDeathRayComing(bot) && !YoggSaronPortalDash(bot))
        return true;

    return std::ranges::any_of(YoggSaronEndingMaladies(bot), [bot](Position const& holder)
                               { return bot->GetExactDist2d(holder) < ULDUAR_YOGG_SARON_MALADY_DODGE_RADIUS; }) ||
           InYoggSaronCrushWedge(GetYoggSaronCrushWedges(bot, ULDUAR_YOGG_SARON_CRUSH_RANGE), bot->GetPositionX(),
                                 bot->GetPositionY(), ULDUAR_YOGG_SARON_CRUSH_TRIGGER_ARC) ||
           YoggSaronInCrusherReach(bot, ULDUAR_YOGG_SARON_CRUSHER_REACH_TRIGGER_RADIUS) ||
           YoggSaronInBodyKnockback(bot) ||
           !GetYoggSaronNovaThreats(bot, ULDUAR_YOGG_SARON_SHADOW_NOVA_TRIGGER_RADIUS).empty();
}

bool DodgePhase2Hazards(YoggSaronWalker& legs, Player* bot)
{
    Hazards set{ULDUAR_YOGG_SARON_P2_SPACING_SEARCH_RADIUS, ULDUAR_YOGG_SARON_P2_SPACING_MAX_FROM_MIDDLE};
    for (Position const& holder : YoggSaronEndingMaladies(bot))
    {
        set.fallback.emplace_back(holder, ULDUAR_YOGG_SARON_MALADY_CLEAR_RADIUS);
        set.cutsWalk = set.cutsWalk || bot->GetExactDist2d(holder) < ULDUAR_YOGG_SARON_MALADY_CLEAR_RADIUS;
    }

    set.fallback.emplace_back(ULDUAR_YOGG_SARON_MIDDLE, ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS);
    for (Position const& reach :
         GetYoggSaronCrusherReaches(bot, set.searchRadius + ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS))
        set.fallback.emplace_back(reach, ULDUAR_YOGG_SARON_CRUSHER_REACH_CLEAR_RADIUS);

    AddNovas(bot, set);

    std::vector<YoggSaronRayLeg::Leg> const legsOfRays =
        YoggSaronDeathRayLegs(bot, set.searchRadius + ULDUAR_YOGG_SARON_DEATH_RAY_CLEAR_RADIUS);
    AddRays(bot, set, legsOfRays);

    std::vector<Position> const wedges =
        GetYoggSaronCrushWedges(bot, set.searchRadius + ULDUAR_YOGG_SARON_CRUSH_RANGE);
    if (!wedges.empty())
        set.fallbackClear = [wedges](float x, float y)
        { return !InYoggSaronCrushWedge(wedges, x, y, ULDUAR_YOGG_SARON_CRUSH_CLEAR_ARC); };

    if (!wedges.empty() || !legsOfRays.empty())
        set.clear = [legsOfRays, offWedges = set.fallbackClear](float x, float y)
        {
            return Agrees(offWedges, x, y) &&
                   std::ranges::none_of(legsOfRays, [x, y](YoggSaronRayLeg::Leg const& leg) {
                       return YoggSaronRayLeg::Gap(leg, x, y) < ULDUAR_YOGG_SARON_DEATH_RAY_LEG_CLEAR_RADIUS;
                   });
        };

    PreferPhase2Spot(bot, set);
    return StepClear(legs, bot, set, Mine(bot).phase2Dodge);
}

bool SkullsBehindTarget(Player* bot)
{
    if (!YoggSaronOnBrainLevel(bot) || !AiOf(bot)->CanMove())
        return false;

    Unit* target = CurrentTargetOf(bot);
    return target && target->IsAlive() && YoggSaronSkullsInArc(bot);
}

bool StepClearOfSkulls(YoggSaronWalker& legs, Player* bot)
{
    Position const* middle = YoggSaronRoomMiddle(bot);
    Unit* target = CurrentTargetOf(bot);
    if (!middle || !target || !target->IsAlive())
        return false;

    std::vector<Position> const skulls = YoggSaronSkullsWithin(bot, ULDUAR_YOGG_SARON_LAUGHING_SKULL_RADIUS);
    if (skulls.empty())
        return false;

    Hazards set{ULDUAR_YOGG_SARON_ILLUSION_FACING_SEARCH_RADIUS, ULDUAR_YOGG_SARON_STORMWIND_KEEPER_RADIUS, *middle};
    for (Position const& skull : skulls)
        set.circles.emplace_back(skull, ULDUAR_YOGG_SARON_SKULL_CLEAR_RADIUS);

    if (PlayerbotAI::IsRanged(bot))
        set.circles.emplace_back(target->GetPosition(), bot->getClass() == CLASS_HUNTER
                                                            ? ULDUAR_YOGG_SARON_ILLUSION_FACING_HUNTER_GAP
                                                            : ULDUAR_YOGG_SARON_ILLUSION_FACING_RANGED_GAP);

    set.clear = [skulls, at = target->GetPosition(), reach = ReachOf(bot)](float x, float y)
    { return at.GetExactDist2d(x, y) <= reach && YoggSaronFacingClearOfSkulls(skulls, Position(x, y), at); };
    return StepClear(legs, bot, set, Mine(bot).skullDodge);
}
}
