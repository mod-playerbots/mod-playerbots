/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironApproach.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "AiObjectContext.h"
#include "EncounterHelpers.h"
#include "Group.h"
#include "MimironDodges.h"
#include "MimironHazards.h"
#include "MimironSpread.h"
#include "MimironWedge.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "UldHardMode.h"
#include "UldTargets.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldMimiron
{
namespace
{
bool FindMimironApproachSpot(PlayerbotAI* botAI, Player* bot, Unit* target, float range, bool roundFire,
                             Position& out)
{
    if (!botAI || !bot || !target)
        return false;

    if (bot->IsWithinCombatRange(target, range))
        return false;

    MimironFirefighterHazards const hazards = GetMimironFirefighterHazards(botAI);
    if (roundFire && hazards.flames.empty())
        return false;

    MimironMarkers const markers = GetMimironMarkers(botAI);
    Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001);
    MimironRapidBurstWindow const burst =
        vx001 ? GetMimironRapidBurstWindow(botAI, bot, vx001) : MimironRapidBurstWindow();
    auto const standable = [&](Position const& spot)
    {
        return IsMimironSpotStandable(bot, spot, markers, hazards) &&
               IsMimironSpotRapidBurstSafe(vx001, burst, spot) &&
               (roundFire || IsMimironLegMineSafe(bot->GetPosition(), markers.mines, spot));
    };

    float const stop = range + bot->GetCombatReach() + target->GetCombatReach();
    float const radius = std::max(1.0f, stop - ULDUAR_MIMIRON_APPROACH_INSET);

    float const towardBot = target->GetAngle(bot->GetPositionX(), bot->GetPositionY());
    for (uint32 step = 0; step < ULDUAR_MIMIRON_STAND_IN_BEARINGS; ++step)
    {
        float const turn = static_cast<float>((step + 1) / 2) * ULDUAR_MIMIRON_STAND_IN_BEARING_STEP;
        float const bearing = towardBot + (step % 2 ? turn : -turn);
        Position const candidate(target->GetPositionX() + radius * std::cos(bearing),
                                 target->GetPositionY() + radius * std::sin(bearing),
                                 bot->GetPositionZ());
        if (!standable(candidate))
            continue;

        if (roundFire && step == 0)
            return false;

        out = candidate;
        return true;
    }

    return false;
}
}

float GetMimironApproachRange(PlayerbotAI* botAI, Player* bot)
{
    if (!botAI || !bot)
        return 0.0f;

    return PlayerbotAI::IsMelee(bot) ? sPlayerbotAIConfig.MeleeDistance : botAI->GetRange("spell");
}

bool GetMimironTargetApproach(PlayerbotAI* botAI, Player* bot, Unit* target, float range,
                              Position& out)
{
    return FindMimironApproachSpot(botAI, bot, target, range, true, out);
}

bool GetMimironSightApproach(PlayerbotAI* botAI, Player* bot, Unit* target, float range,
                             Position& out)
{
    return FindMimironApproachSpot(botAI, bot, target, range, false, out);
}

std::vector<MimironApproach> GetMimironSlotApproaches(PlayerbotAI* botAI, Player* bot, Position const& slot,
                                                      MimironFirefighterHazards const& hazards)
{
    std::vector<MimironApproach> approaches;
    if (!botAI || !bot)
        return approaches;

    UldTargetReadScope const share(botAI);
    MimironMarkers const markers = GetMimironMarkers(botAI);
    Unit* vx001 = GetUldUnitByEntry(botAI, NPC_VX001);
    MimironRapidBurstWindow const burst =
        vx001 ? GetMimironRapidBurstWindow(botAI, bot, vx001) : MimironRapidBurstWindow();
    MimironBarrageWindow const barrage =
        vx001 ? GetMimironBarrageWindow(bot, vx001) : MimironBarrageWindow();

    float const speed = bot->GetSpeed(MOVE_RUN);
    auto const coneClear = [&](Position const& spot)
    {
        float const travel = speed > 0.0f
                                 ? bot->GetExactDist2d(spot.GetPositionX(), spot.GetPositionY()) / speed
                                 : 0.0f;
        return IsMimironSpotBarrageSafe(vx001, barrage, spot, travel);
    };

    auto const standable = [&](Position const& spot)
    {
        return IsMimironSpotStandable(bot, spot, markers, hazards) &&
               IsMimironSpotRapidBurstSafe(vx001, burst, spot) && coneClear(spot);
    };

    Position goal = slot;
    if (!IsMimironSpotStandable(bot, slot, markers, hazards) || !coneClear(slot))
    {
        if (bot->GetExactDist2d(slot.GetPositionX(), slot.GetPositionY()) <=
                ULDUAR_MIMIRON_SLOT_SUBSTITUTE_RADIUS &&
            IsMimironSpotStandable(bot, bot->GetPosition(), markers, hazards))
            return approaches;

        if (!vx001 && GetUldUnitByEntry(botAI, NPC_LEVIATHAN_MKII) &&
            !GetUldUnitByEntry(botAI, NPC_AERIAL_COMMAND_UNIT))
            return approaches;

        bool const meleeRing = vx001 && !PlayerbotAI::IsRanged(bot) && IsMimironPhase2(botAI);
        MimironBurstSector const sector =
            meleeRing ? GetMimironOtherGroupSector(botAI, bot, vx001) : MimironBurstSector();
        MimironBurstSector const clump =
            meleeRing ? GetMimironOtherClumpSector(botAI, bot, vx001) : MimironBurstSector();
        float const meleeReach =
            vx001 ? vx001->GetCombatReach() + ULDUAR_MIMIRON_PHASE2_MELEE_REACH_MARGIN : 0.0f;

        std::vector<Position> others;
        if (Group* group = meleeRing ? nullptr : bot->GetGroup())
        {
            for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            {
                Player* member = ref->GetSource();
                if (member && member != bot && member->IsAlive() && member->IsInMap(bot))
                    others.push_back(member->GetPosition());
            }
        }

        float const towardBot = slot.GetAngle(bot->GetPositionX(), bot->GetPositionY());
        bool found = false;
        for (float radius = ULDUAR_MIMIRON_STAND_IN_RING_STEP;
             radius <= ULDUAR_MIMIRON_SLOT_SUBSTITUTE_RADIUS_WIDE + 0.01f && !found;
             radius += ULDUAR_MIMIRON_STAND_IN_RING_STEP)
        {
            for (uint32 step = 0; step < ULDUAR_MIMIRON_STAND_IN_BEARINGS && !found; ++step)
            {
                float const turn = static_cast<float>((step + 1) / 2) * ULDUAR_MIMIRON_STAND_IN_BEARING_STEP;
                float const bearing = towardBot + (step % 2 ? turn : -turn);
                Position const candidate(slot.GetPositionX() + radius * std::cos(bearing),
                                         slot.GetPositionY() + radius * std::sin(bearing),
                                         slot.GetPositionZ());
                if (!standable(candidate))
                    continue;

                if (meleeRing)
                {
                    float const reach = candidate.GetExactDist2d(vx001);
                    if (reach < ULDUAR_MIMIRON_BARRAGE_MELEE_RING_MIN || reach > meleeReach ||
                        IsMimironSpotInSector(vx001, sector, candidate) ||
                        IsMimironSpotInSector(vx001, clump, candidate))
                        continue;
                }

                bool crowded = false;
                for (Position const& other : others)
                {
                    if (candidate.GetExactDist2d(other.GetPositionX(), other.GetPositionY()) <
                        ULDUAR_MIMIRON_DISPERSE_DISTANCE)
                    {
                        crowded = true;
                        break;
                    }
                }

                if (!crowded)
                {
                    goal = candidate;
                    found = true;
                }
            }
        }

        if (!found)
            return approaches;
    }

    Position const from = bot->GetPosition();
    bool const directFireSafe = IsMimironLegFireSafe(from, hazards, goal);
    bool const directMineSafe = IsMimironLegMineSafe(from, markers.mines, goal);
    bool const directBombSafe = IsMimironLegBombSafe(from, hazards, goal);
    bool const directRocketSafe = IsMimironLegRocketSafe(from, markers.rockets, goal);
    bool const directBlastSafe = directBombSafe && directRocketSafe;
    if (directFireSafe && directMineSafe && directBlastSafe)
    {
        approaches.push_back({goal});
        return approaches;
    }

    if (!directFireSafe && directMineSafe && directBlastSafe &&
        bot->GetHealthPct() >= ULDUAR_MIMIRON_FLAMES_CROSS_HEALTH_PCT)
    {
        MimironLegBurn const burn = MeasureMimironLegBurn(from, hazards, goal);
        if (burn.overlap <= 1 && burn.yards <= ULDUAR_MIMIRON_FLAMES_CROSS_MAX)
            approaches.push_back({goal, burn.yards});
    }

    auto const legBlastSafe = [&](Position const& start, Position const& end)
    {
        return IsMimironLegBombSafe(start, hazards, end) && IsMimironLegRocketSafe(start, markers.rockets, end);
    };

    auto const legSafe = [&](Position const& start, Position const& end)
    {
        return IsMimironLegFireSafe(start, hazards, end) && IsMimironLegMineSafe(start, markers.mines, end) &&
               legBlastSafe(start, end);
    };

    float const distance = from.GetExactDist2d(goal.GetPositionX(), goal.GetPositionY());
    float const bearing = from.GetAngle(goal.GetPositionX(), goal.GetPositionY());
    std::vector<Position> waypoints;
    for (float degrees : ULDUAR_MIMIRON_DETOUR_TURNS_DEG)
    {
        float const turn = degrees * static_cast<float>(M_PI) / 180.0f;
        float const leg = 0.5f * distance / std::cos(turn);
        for (float sign : {1.0f, -1.0f})
        {
            Position const waypoint(from.GetPositionX() + leg * std::cos(bearing + sign * turn),
                                    from.GetPositionY() + leg * std::sin(bearing + sign * turn),
                                    from.GetPositionZ());
            if (!standable(waypoint))
                continue;

            waypoints.push_back(waypoint);
            if (legSafe(from, waypoint) && legSafe(waypoint, goal))
                approaches.push_back({waypoint});
        }
    }

    if (directFireSafe && directBlastSafe && bot->GetHealthPct() >= ULDUAR_MIMIRON_MINE_CROSS_HEALTH_PCT &&
        CountMimironLegHazards(from, markers.mines, ULDUAR_MIMIRON_MINE_LEG_CLEARANCE, goal) <= 1)
        approaches.push_back({goal, 0.0f, true});

    if (!approaches.empty() || distance <= ULDUAR_MIMIRON_SLOT_STRANDED_DISTANCE ||
        bot->GetHealthPct() < ULDUAR_MIMIRON_FLAMES_CROSS_HEALTH_PCT || MimironPhase1Active(botAI))
        return approaches;

    std::optional<MimironApproach> leastBurn;
    if (directMineSafe && directBlastSafe)
        leastBurn = MimironApproach{goal, MeasureMimironLegBurn(from, hazards, goal).yards};

    for (Position const& waypoint : waypoints)
    {
        if (!IsMimironLegMineSafe(from, markers.mines, waypoint) ||
            !IsMimironLegMineSafe(waypoint, markers.mines, goal) || !legBlastSafe(from, waypoint) ||
            !legBlastSafe(waypoint, goal))
            continue;

        float const yards = MeasureMimironLegBurn(from, hazards, waypoint).yards +
                            MeasureMimironLegBurn(waypoint, hazards, goal).yards;
        if (!leastBurn || yards < leastBurn->burn)
            leastBurn = MimironApproach{waypoint, yards};
    }

    if (leastBurn)
        approaches.push_back(*leastBurn);

    return approaches;
}

bool IsMimironTargetApproachDue(PlayerbotAI* botAI, Player* bot)
{
    AiObjectContext* context = botAI->GetAiObjectContext();
    if (!IsMimironHardModeActive(botAI) || !IsMimironEngaged(botAI))
        return false;

    if (IsMimironBarrageUp(botAI))
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target || !target->IsAlive())
        return false;

    Position slot;
    if (GetMimironSpreadSlot(botAI, bot, slot))
        return false;

    Position approach;
    return GetMimironTargetApproach(botAI, bot, target, GetMimironApproachRange(botAI, bot),
                                    approach);
}
}
