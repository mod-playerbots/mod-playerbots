/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "JaraxxusFlames.h"

#include <algorithm>
#include <cmath>

#include "Creature.h"
#include "Player.h"
#include "Playerbots.h"
#include "JaraxxusPortals.h"
#include "Unit.h"

using namespace EncounterHelpers;
using namespace TrialOfTheCrusaderHelpers;

namespace ToCJaraxxus
{
namespace
{
constexpr float JARAXXUS_FLAME_CARRIER_RAID_SCAN = 40.0f;

float DistanceToSegment2d(Position const& point, Position const& from, Position const& to)
{
    float const dx = to.GetPositionX() - from.GetPositionX();
    float const dy = to.GetPositionY() - from.GetPositionY();
    float const lengthSq = dx * dx + dy * dy;

    float t = 0.0f;
    if (lengthSq > 0.0f)
    {
        t = ((point.GetPositionX() - from.GetPositionX()) * dx + (point.GetPositionY() - from.GetPositionY()) * dy) /
            lengthSq;
        t = std::clamp(t, 0.0f, 1.0f);
    }

    return point.GetExactDist2d(from.GetPositionX() + t * dx, from.GetPositionY() + t * dy);
}

bool CirclesCrossPath(std::vector<Position> const& centres, float radius, Position const& from, Position const& to)
{
    for (Position const& centre : centres)
    {
        float const limit = std::min(radius, centre.GetExactDist2d(from) - 0.1f);
        if (DistanceToSegment2d(centre, from, to) < limit)
            return true;
    }

    return false;
}

bool FlameCrossesPath(JaraxxusScan const& scan, Position const& from, Position const& to)
{
    return CirclesCrossPath(scan.flames, JARAXXUS_LEGION_FLAME_CLEAR, from, to);
}

std::vector<Position> SelectablePortals(Player* bot, JaraxxusScan const& scan)
{
    std::vector<Position> portals;
    for (ObjectGuid guid : scan.portals)
    {
        Creature* portal = ResolveAlive(bot, guid);
        if (portal && !portal->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            portals.push_back(portal->GetPosition());
    }

    return portals;
}

bool DeriveCarrierSpot(Player* bot, JaraxxusScan const& scan, float heading, Position& spot)
{
    std::vector<HazardCircle> flames;
    AddFlameHazards(bot, scan, flames);
    flames.emplace_back(bot->GetPosition(), JARAXXUS_LEGION_FLAME_CLEAR);

    Position const from = bot->GetPosition();
    std::vector<Position> const portals = SelectablePortals(bot, scan);
    std::vector<HazardCircle> offPortals = flames;
    for (Position const& portal : portals)
        offPortals.emplace_back(portal, JARAXXUS_PORTAL_CLEAR);

    Position const preferNear(bot->GetPositionX() + std::cos(heading) * 2.0f * JARAXXUS_FLAME_CARRIER_MIN_LEG,
                              bot->GetPositionY() + std::sin(heading) * 2.0f * JARAXXUS_FLAME_CARRIER_MIN_LEG,
                              bot->GetPositionZ());

    std::vector<Position> healers;
    std::vector<Player*> const members = AliveMembersOnMap(bot);
    for (Player* member : members)
        if (member != bot && PlayerbotAI::IsHeal(member))
            healers.push_back(member->GetPosition());

    auto const healable = [&healers](float x, float y)
    {
        return healers.empty() || std::any_of(healers.begin(), healers.end(), [x, y](Position const& healer)
                                              { return healer.GetExactDist2d(x, y) <= JARAXXUS_CARRIER_HEALER_REACH; });
    };

    HazardSweepCache cache;
    auto const sweep = [&](std::vector<HazardCircle> const& hazards, bool bound, bool offPortal)
    {
        auto const accept = [&](float x, float y)
        {
            if (bot->GetExactDist2d(x, y) < JARAXXUS_FLAME_CARRIER_MIN_LEG || (bound && !healable(x, y)))
                return false;

            return !offPortal ||
                   !CirclesCrossPath(portals, JARAXXUS_PORTAL_CLEAR, from, Position(x, y, from.GetPositionZ()));
        };
        return FindNearestPositionClearOfHazards(bot, hazards, JARAXXUS_LEGION_FLAME_SEARCH, SWEEP_RING_STEP,
                                                 SWEEP_ANGLE_STEP, &preferNear, accept, &cache);
    };

    Unit* boss = FindJaraxxus(bot);
    if (boss && boss->GetVictim() == bot)
    {
        spot = sweep(offPortals, true, true);
    }
    else
    {
        std::vector<HazardCircle> hazards = offPortals;
        for (Player* member : members)
            if (member != bot && bot->GetExactDist2d(member) <= JARAXXUS_FLAME_CARRIER_RAID_SCAN)
                hazards.emplace_back(member->GetPosition(), JARAXXUS_FLAME_CARRIER_RAID_CLEAR);

        if (boss)
            hazards.emplace_back(boss->GetPosition(), JARAXXUS_FLAME_CARRIER_BOSS_CLEAR);

        spot = sweep(hazards, true, true);
        if (IsEmptyPosition(spot))
            spot = sweep(offPortals, true, true);
    }

    if (IsEmptyPosition(spot) && !healers.empty())
        spot = sweep(offPortals, false, true);

    if (IsEmptyPosition(spot) && !portals.empty())
        spot = sweep(flames, false, false);

    return !IsEmptyPosition(spot);
}

bool DeriveDodgeSpot(Player* bot, JaraxxusScan const& scan, Position& spot)
{
    std::vector<HazardCircle> flames;
    AddFlameHazards(bot, scan, flames);

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    Unit* target = botAI ? botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() : nullptr;
    if (target && !target->IsAlive())
        target = nullptr;

    Unit* held = botAI ? GetJaraxxusPortalToClear(botAI) : nullptr;
    std::vector<HazardCircle> hazards = flames;
    std::vector<Position> heldPortal;
    if (held)
    {
        hazards.emplace_back(held->GetPosition(), JARAXXUS_PORTAL_CLEAR);
        heldPortal.push_back(held->GetPosition());
    }

    bool const ranged = PlayerbotAI::IsRanged(bot);
    Position anchor;
    Position const* preferNear = nullptr;
    if (!ranged)
    {
        if (Unit* toward = target && target != held ? target : FindJaraxxus(bot))
        {
            anchor = toward->GetPosition();
            preferNear = &anchor;
        }
    }

    float reach = 0.0f;
    if (target && target != held)
    {
        float const range = ranged ? botAI->GetRange("spell") : sPlayerbotAIConfig.MeleeDistance;
        reach = range + bot->GetCombatReach() + target->GetCombatReach() - JARAXXUS_DODGE_REACH_MARGIN;
    }

    Position const from = bot->GetPosition();
    HazardSweepCache cache;
    auto const sweep = [&](std::vector<HazardCircle> const& circles, bool keepReach, bool checkWalk)
    {
        auto const accept = [&](float x, float y)
        {
            if (keepReach && target->GetExactDist2d(x, y) > reach)
                return false;

            if (!checkWalk)
                return true;

            Position const to(x, y, from.GetPositionZ());
            return !FlameCrossesPath(scan, from, to) && !CirclesCrossPath(heldPortal, JARAXXUS_PORTAL_CLEAR, from, to);
        };
        return FindNearestPositionClearOfHazards(bot, circles, JARAXXUS_LEGION_FLAME_SEARCH, SWEEP_RING_STEP,
                                                 SWEEP_ANGLE_STEP, preferNear, accept, &cache);
    };

    spot = Position();
    if (reach > 0.0f)
        spot = sweep(hazards, true, true);

    if (IsEmptyPosition(spot))
        spot = sweep(hazards, false, true);

    if (IsEmptyPosition(spot))
        spot = sweep(flames, false, false);

    return !IsEmptyPosition(spot);
}
}

void AddFlameHazards(Player* bot, JaraxxusScan const& scan, std::vector<HazardCircle>& hazards)
{
    for (Position const& flame : scan.flames)
        if (bot->GetExactDist2d(flame) <= JARAXXUS_LEGION_FLAME_SEARCH + JARAXXUS_LEGION_FLAME_CLEAR)
            hazards.emplace_back(flame, JARAXXUS_LEGION_FLAME_CLEAR);
}

JaraxxusFlameRole GetJaraxxusFlameRole(Player* bot)
{
    JaraxxusScan const* scan = ScanFor(bot);
    if (!scan || !bot->IsAlive())
        return JaraxxusFlameRole::None;

    if (IsLegionFlameCarrier(bot))
        return JaraxxusFlameRole::Carrier;

    for (Position const& flame : scan->flames)
        if (bot->GetExactDist2d(flame) < JARAXXUS_LEGION_FLAME_TRIGGER)
            return JaraxxusFlameRole::Dodge;

    return JaraxxusFlameRole::None;
}

float GetLegionFlameCarrierHeading(Player* bot)
{
    if (!bot)
        return 0.0f;

    Unit* boss = FindJaraxxus(bot);
    Position const from = boss ? boss->GetPosition() : ARENA_CENTER;
    return from.GetAngle(bot);
}

bool DeriveLegionFlameSpot(Player* bot, JaraxxusFlameRole role, float heading, Position& spot)
{
    JaraxxusScan const* scan = ScanFor(bot);
    if (!scan)
        return false;

    switch (role)
    {
        case JaraxxusFlameRole::Carrier:
            return DeriveCarrierSpot(bot, *scan, heading, spot);
        case JaraxxusFlameRole::Dodge:
            return DeriveDodgeSpot(bot, *scan, spot);
        default:
            return false;
    }
}

bool IsLegionFlameSpotClear(PlayerbotAI* botAI, Position const& spot)
{
    JaraxxusScan const* scan = botAI ? ScanFor(botAI->GetBot()) : nullptr;
    if (!scan)
        return true;

    for (Position const& flame : scan->flames)
        if (flame.GetExactDist2d(spot) < JARAXXUS_LEGION_FLAME_CLEAR)
            return false;

    return true;
}

bool LegionFlameCrossesPath(Player* bot, Position const& to)
{
    JaraxxusScan const* scan = ScanFor(bot);
    return scan && FlameCrossesPath(*scan, bot->GetPosition(), to);
}

bool DeriveLegionFlameDetour(Player* bot, Position const& anchor, float maxStep, Position& spot)
{
    JaraxxusScan const* scan = ScanFor(bot);
    if (!scan)
        return false;

    std::vector<HazardCircle> hazards;
    AddFlameHazards(bot, *scan, hazards);
    if (hazards.empty())
        return false;

    Position const from = bot->GetPosition();
    auto const reachable = [scan, &from](float x, float y)
    { return !FlameCrossesPath(*scan, from, Position(x, y, from.GetPositionZ())); };

    spot = FindNearestPositionClearOfHazards(bot, hazards, maxStep, SWEEP_RING_STEP, SWEEP_ANGLE_STEP, &anchor,
                                             reachable);
    return !IsEmptyPosition(spot);
}

bool JaraxxusAnyLegionFlame(PlayerbotAI* botAI)
{
    JaraxxusScan const* scan = botAI ? ScanFor(botAI->GetBot()) : nullptr;
    return scan && !scan->flames.empty();
}

bool JaraxxusFlameNear(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    JaraxxusScan const* scan = ScanFor(bot);
    if (!scan)
        return false;

    return std::any_of(scan->flames.begin(), scan->flames.end(), [bot](Position const& flame)
                       { return bot->GetExactDist2d(flame) < JARAXXUS_FLAME_STAND_REACH; });
}
}
