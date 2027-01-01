/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanStations.h"
#include "FlameLeviathanCrew.h"
#include "FlameLeviathanRam.h"
#include "UldScripts.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>

namespace UldFlameLeviathan
{
namespace
{
bool IsFreeChopperDriver(Player* member)
{
    Unit* chopper = DrivenHull(member, NPC_VEHICLE_CHOPPER);
    return chopper && !IsPursued(member) && IsCrewUsable(member) && !ChopperPassenger(chopper) && !PickupFor(member);
}

float TurnToCentre(Unit* boss, float fanHalf)
{
    Position const centre = ArenaCentre();
    if (boss->GetExactDist2d(centre) <= ULDUAR_FL_CENTRE_TURN_DEADZONE)
        return 0.0f;

    float turn = Position::NormalizeOrientation(boss->GetAngle(&centre) - boss->GetOrientation() - float(M_PI));
    if (turn > float(M_PI))
        turn -= 2.0f * float(M_PI);

    float const cap = std::max(0.0f, float(M_PI) / 2.0f - fanHalf);
    return std::clamp(turn, -cap, cap);
}
}

bool IsTarLead(Player* bot)
{
    return IsFreeChopperDriver(bot) &&
           std::ranges::none_of(Raiders(bot), [bot](Player* member)
                                { return member->GetGUID() < bot->GetGUID() && IsFreeChopperDriver(member); });
}

float TarLeadDistance(Player* bot, Unit* boss)
{
    Unit* pursued = PursuedVehicle(bot);
    if (!pursued)
        return ULDUAR_FL_TAR_LEAD_DIST;

    float const room = boss->GetExactDist2d(pursued) - boss->GetCombatReach() - ULDUAR_FL_BATTERING_RAM_RADIUS -
                       bot->GetVehicleBase()->GetObjectSize();
    return std::clamp(room, 0.0f, ULDUAR_FL_TAR_LEAD_DIST);
}

Position AheadOf(Unit* boss, float standDist, float bearingOffset)
{
    return SpotAt(*boss, boss->GetOrientation() + bearingOffset, boss->GetCombatReach() + standDist);
}

Position StationPoint(Player* bot, Unit* boss, float standDist, bool followsBoss)
{
    Unit* own = bot->GetVehicleBase();
    std::set<ObjectGuid> hulls;
    for (Player* member : Raiders(bot))
        if (Unit* hull = member->IsAlive() ? HullOf(member) : nullptr; hull && hull->GetEntry() == own->GetEntry())
            hulls.insert(hull->GetGUID());

    float offset = 0.0f;
    float fanHalf = 0.0f;
    if (hulls.size() > 1)
    {
        float const radius = boss->GetCombatReach() + standDist;
        float const gaps = static_cast<float>(hulls.size() - 1);
        float const spread = std::min(2.0f * std::asin(std::min(1.0f, ULDUAR_FL_STATION_SPACING / (2.0f * radius))),
                                      ULDUAR_FL_STATION_MAX_ARC / gaps);
        fanHalf = gaps * 0.5f * spread;
        offset = static_cast<float>(std::distance(hulls.begin(), hulls.lower_bound(own->GetGUID()))) * spread - fanHalf;
    }

    if (!followsBoss)
        return AheadOf(boss, standDist, float(M_PI) + offset);

    float const lead = boss->isMoving() ? std::min(boss->GetSpeed(MOVE_RUN) * ULDUAR_FL_STATION_LEAD_S,
                                                   ULDUAR_FL_STATION_LEAD_MAX)
                                        : 0.0f;
    return SpotAt(AheadOf(boss, standDist, float(M_PI) + offset + TurnToCentre(boss, fanHalf)),
                  boss->GetOrientation(), lead);
}
}
