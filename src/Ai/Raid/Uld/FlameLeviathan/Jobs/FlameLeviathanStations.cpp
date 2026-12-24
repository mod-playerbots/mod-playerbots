/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanStations.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "FlameLeviathanCrew.h"
#include "Group.h"
#include "Player.h"
#include "UldScripts.h"
#include "Unit.h"

namespace UldFlameLeviathan
{
namespace
{
bool FlameLeviathanChopperOnDuty(Player* driver)
{
    return FlameLeviathanChopperPassenger(driver->GetVehicleBase()) || FlameLeviathanPickupFor(driver);
}
}

bool FlameLeviathanIsTarLead(PlayerbotAI* /*botAI*/, Player* bot)
{
    Unit* base = bot ? bot->GetVehicleBase() : nullptr;
    if (!base || base->GetEntry() != NPC_VEHICLE_CHOPPER || !FlameLeviathanIsDriver(bot))
        return false;

    if (FlameLeviathanIsPursued(bot))
        return false;

    if (!FlameLeviathanCrewUsable(bot) || FlameLeviathanChopperOnDuty(bot))
        return false;

    Group* group = bot->GetGroup();
    if (!group)
        return true;

    ObjectGuid const myGuid = bot->GetGUID();
    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* member = gref->GetSource();
        if (!member || member == bot || !FlameLeviathanCrewUsable(member) || !FlameLeviathanIsDriver(member))
            continue;

        Unit* memberBase = member->GetVehicleBase();
        if (!memberBase || memberBase->GetEntry() != NPC_VEHICLE_CHOPPER)
            continue;

        if (FlameLeviathanIsPursued(member) || FlameLeviathanChopperOnDuty(member))
            continue;

        if (member->GetGUID() < myGuid)
            return false;
    }

    return true;
}

static Position FlameLeviathanOffsetPoint(Unit* boss, float bearing, float standDist)
{
    float const dist = boss->GetCombatReach() + standDist;
    return Position(boss->GetPositionX() + std::cos(bearing) * dist,
                    boss->GetPositionY() + std::sin(bearing) * dist, boss->GetPositionZ());
}

float FlameLeviathanStationBearingOffset(Player* bot, Unit* vehicleBase, float radius, float* fanHalf)
{
    if (fanHalf)
        *fanHalf = 0.0f;

    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!group || !vehicleBase || radius <= 0.0f)
        return 0.0f;

    uint32 const entry = vehicleBase->GetEntry();
    ObjectGuid const myGuid = vehicleBase->GetGUID();

    std::vector<ObjectGuid> seen;
    int32 index = 0;
    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* member = gref->GetSource();
        if (!member || !member->IsAlive())
            continue;

        Unit* base = FlameLeviathanRiddenVehicle(member);
        if (!base || base->GetEntry() != entry)
            continue;

        ObjectGuid const guid = base->GetGUID();
        if (std::find(seen.begin(), seen.end(), guid) != seen.end())
            continue;

        seen.push_back(guid);
        if (guid < myGuid)
            ++index;
    }

    int32 const count = static_cast<int32>(seen.size());
    if (count < 2)
        return 0.0f;

    float spread = 2.0f * std::asin(std::min(1.0f, ULDUAR_FL_STATION_SPACING / (2.0f * radius)));

    spread = std::min(spread, ULDUAR_FL_STATION_MAX_ARC / static_cast<float>(count - 1));

    if (fanHalf)
        *fanHalf = static_cast<float>(count - 1) * 0.5f * spread;

    return (static_cast<float>(index) - static_cast<float>(count - 1) * 0.5f) * spread;
}

float FlameLeviathanCentreTurn(Unit* boss, float fanHalf)
{
    Position const centre = FlameLeviathanArenaCentre();
    if (!boss || boss->GetExactDist2d(centre) <= ULDUAR_FL_CENTRE_TURN_DEADZONE)
        return 0.0f;

    float turn = Position::NormalizeOrientation(boss->GetAngle(centre.GetPositionX(), centre.GetPositionY()) -
                                                (boss->GetOrientation() + float(M_PI)));
    if (turn > float(M_PI))
        turn -= 2.0f * float(M_PI);

    float const cap = std::max(0.0f, float(M_PI) / 2.0f - fanHalf);
    return std::clamp(turn, -cap, cap);
}

float FlameLeviathanStationLead(Unit* boss)
{
    if (!boss || !boss->isMoving())
        return 0.0f;

    return std::min(boss->GetSpeed(MOVE_RUN) * ULDUAR_FL_STATION_LEAD_S, ULDUAR_FL_STATION_LEAD_MAX);
}

Position FlameLeviathanRearPoint(Unit* boss, float standDist, float bearingOffset, float lead)
{
    Position point = FlameLeviathanOffsetPoint(boss, boss->GetOrientation() + M_PI + bearingOffset, standDist);
    if (lead <= 0.0f)
        return point;

    point.Relocate(point.GetPositionX() + std::cos(boss->GetOrientation()) * lead,
                   point.GetPositionY() + std::sin(boss->GetOrientation()) * lead, point.GetPositionZ());
    return point;
}

Position FlameLeviathanLeadPoint(Unit* boss, float standDist)
{
    return FlameLeviathanOffsetPoint(boss, boss->GetOrientation(), standDist);
}

float FlameLeviathanTarLeadDistance(Unit* boss, Unit* pursued, float size)
{
    if (!boss)
        return 0.0f;

    if (!pursued)
        return ULDUAR_FL_TAR_LEAD_DIST;

    float const room = boss->GetExactDist2d(pursued) - boss->GetCombatReach() -
                       ULDUAR_FL_BATTERING_RAM_RADIUS - size;

    return room <= 0.0f ? 0.0f : std::min(ULDUAR_FL_TAR_LEAD_DIST, room);
}
}
