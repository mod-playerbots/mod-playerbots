/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FollowActions.h"
#include "Event.h"
#include "Formations.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "MotionMaster.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "ServerFacade.h"
#include "Transport.h"
#include "TransportMgr.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace
{
constexpr float LIFT_MIN_TRAVEL = 8.0f;
constexpr float LIFT_LEVEL_HEIGHT = 8.0f;
constexpr float LIFT_FOLLOW_RANGE = 40.0f;
constexpr float LIFT_WAIT_DISTANCE = 10.0f;
constexpr float LANDING_MIN_OFFSET = 0.5f;
constexpr float LANDING_MAX_REACH = 20.0f;

// Returns false when the master is at the centre, so no direction is known.
bool LandingTowardMaster(Player* master, WorldPosition const& centre, WorldPosition& landing)
{
    float const dx = master->GetPositionX() - centre.GetPositionX();
    float const dy = master->GetPositionY() - centre.GetPositionY();
    float const len = std::sqrt(dx * dx + dy * dy);
    if (len < LANDING_MIN_OFFSET)
        return false;

    float const reach = std::min(len, LANDING_MAX_REACH);
    landing = WorldPosition(master->GetMapId(), centre.GetPositionX() + dx / len * reach,
                            centre.GetPositionY() + dy / len * reach, master->GetPositionZ());
    return true;
}

bool IsLift(Transport* transport)
{
    if (!transport || !transport->IsStaticTransport())
        return false;

    TransportAnimation const* animation = sTransportMgr->GetTransportAnimInfo(transport->GetEntry());
    if (!animation || animation->Path.empty())
        return false;

    float low = animation->Path.begin()->second->Z;
    float high = low;
    for (auto const& [time, node] : animation->Path)
    {
        low = std::min(low, node->Z);
        high = std::max(high, node->Z);
    }

    return high - low >= LIFT_MIN_TRAVEL;
}
}  // namespace

bool FollowAction::FollowOnLift(Player* master)
{
    Transport* const masterRide = master->GetTransport();
    Transport* const botRide = bot->GetTransport();

    if (IsLift(botRide))
    {
        if (masterRide == botRide)
            return true;

        WorldPosition const liftFloor = GetLiftFloor(botRide);
        if (master->GetExactDist2d(liftFloor) < LIFT_FOLLOW_RANGE &&
            std::fabs(master->GetPositionZ() - bot->GetPositionZ()) > LIFT_LEVEL_HEIGHT)
            return true;

        WorldPosition landing(master);
        LandingTowardMaster(master, liftFloor, landing);

        if (LeaveTransport(botRide, landing) == TransportStep::Done)
            ClearRideState();

        return true;
    }

    Transport* lift = nullptr;
    if (IsLift(masterRide))
    {
        if (bot->GetExactDist2d(GetLiftFloor(masterRide)) < LIFT_FOLLOW_RANGE)
            lift = masterRide;
    }
    else if (std::fabs(master->GetPositionZ() - bot->GetPositionZ()) > LIFT_LEVEL_HEIGHT)
    {
        float best = LIFT_FOLLOW_RANGE;
        for (Transport* transport : bot->GetMap()->GetAllTransports())
        {
            if (!transport->IsStaticTransport())
                continue;

            WorldPosition const liftFloor = GetLiftFloor(transport);
            if (master->GetExactDist2d(liftFloor) > LIFT_FOLLOW_RANGE)
                continue;

            float const dist = bot->GetExactDist2d(liftFloor);
            if (dist >= best || !bot->InSamePhase(transport) || !IsLift(transport))
                continue;

            best = dist;
            lift = transport;
        }
    }

    if (!lift)
        return false;

    WorldPosition const liftFloor = GetLiftFloor(lift);
    float const toLift = bot->GetExactDist2d(liftFloor);
    if (toLift > LIFT_WAIT_DISTANCE)
    {
        float const k = LIFT_WAIT_DISTANCE * 0.8f / toLift;
        MoveTo(bot->GetMapId(), liftFloor.GetPositionX() + (bot->GetPositionX() - liftFloor.GetPositionX()) * k,
               liftFloor.GetPositionY() + (bot->GetPositionY() - liftFloor.GetPositionY()) * k, bot->GetPositionZ());
        return true;
    }

    switch (BoardLift(lift->GetEntry()))
    {
        case TransportStep::Done:
            AI_VALUE(LastMovement&, "last movement").lastTransportEntry = lift->GetEntry();
            break;
        case TransportStep::NotReady:
            if (bot->isMoving())
                bot->StopMoving();
            break;
        default:
            break;
    }

    return true;
}

bool FollowAction::IsRouteRide(Transport* ride)
{
    return AI_VALUE(LastMovement&, "last movement").lastTransportEntry == ride->GetEntry();
}

bool FollowAction::LeaveMovingTransport(Player* master, Transport* ride)
{
    if (!IsTransportStopped(ride))
        return false;

    WorldPosition landing = GetStopDock(ride);
    if (landing.GetMapId() == MAPID_INVALID && !LandingTowardMaster(master, GetLiftFloor(ride), landing))
        return false;

    TransportStep const step = LeaveTransport(ride, landing);
    if (step == TransportStep::Done)
        ClearRideState();

    return step != TransportStep::NotReady;
}

bool FollowAction::Execute(Event /*event*/)
{
    Formation* formation = AI_VALUE(Formation*, "formation");
    std::string const target = formation->GetTargetName();

    // Transport handling for moving transports only (boats/zeppelins).
    Player* master = botAI->GetMaster();
    if (master && master->IsInWorld() && bot->IsInWorld() && bot->GetMapId() == master->GetMapId())
    {
        Map* map = master->GetMap();
        uint32 const mapId = bot->GetMapId();
        Transport* transport = nullptr;
        bool masterOnTransport = false;

        if (master->GetTransport())
        {
            transport = master->GetTransport();
            masterOnTransport = true;
        }
        else if (map)
        {
            transport = GetTransportForPosTolerant(map, master, master->GetPhaseMask(),
                master->GetPositionX(), master->GetPositionY(), master->GetPositionZ());
            masterOnTransport = (transport != nullptr);
        }

        Transport* const botRide = bot->GetTransport();
        if (botRide && !botRide->IsStaticTransport() && master->GetTransport() != botRide && !IsRouteRide(botRide))
            return LeaveMovingTransport(master, botRide);

        if (FollowOnLift(master))
            return true;

        // Ignore static transports (elevators/trams): only keep boats/zeppelins here.
        if (transport && transport->IsStaticTransport())
            transport = nullptr;

        if (transport && map && bot->GetTransport() != transport)
        {
            if (IsStandingOnTransport(transport, bot))
            {
                transport->AddPassenger(bot, true);
                bot->StopMovingOnCurrentPos();
                return true;
            }

            if (IsMovingAllowed())
            {
                TransportStep const step = BoardTransport(transport);
                if (step == TransportStep::Done || step == TransportStep::Walking)
                    return true;
            }

            float const boardingAssistDistance = 60.0f;
            float const dist2d = ServerFacade::instance().GetDistance2d(bot, master);
            bool const inAssist = ServerFacade::instance().IsDistanceLessOrEqualThan(dist2d, boardingAssistDistance);

            if (inAssist)
            {
                float destX = masterOnTransport ? master->GetPositionX() : transport->GetPositionX();
                float destY = masterOnTransport ? master->GetPositionY() : transport->GetPositionY();
                float destZ = masterOnTransport ? master->GetPositionZ() : transport->GetPositionZ();
                float edgeX = 0.0f;
                float edgeY = 0.0f;
                float edgeZ = 0.0f;

                if (masterOnTransport &&
                    FindBoardingPointOnTransport(map, transport, master,
                        master->GetPositionX(), master->GetPositionY(), master->GetPositionZ(),
                        bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                        edgeX, edgeY, edgeZ))
                {
                    destX = edgeX;
                    destY = edgeY;
                    destZ = edgeZ;
                }

                MovementPriority const priority = botAI->GetState() == BOT_STATE_COMBAT
                    ? MovementPriority::MOVEMENT_COMBAT
                    : MovementPriority::MOVEMENT_NORMAL;

                if (!IsMovingAllowed())
                    return false;

                if (!IsMoveAccepted(destX, destY, destZ, priority))
                    return bot->isMoving();

                if (bot->IsSitState())
                    bot->SetStandState(UNIT_STAND_STATE_STAND);

                bot->CastStop();

                MotionMaster* mm = bot->GetMotionMaster();
                if (!mm)
                    return false;

                mm->MovePoint(
                    /*id*/ 0,
                    /*coords*/ destX, destY, destZ,
                    /*forcedMovement*/ FORCED_MOVEMENT_NONE,
                    /*speed*/ 0.0f,
                    /*orientation*/ 0.0f,
                    /*generatePath*/ false,
                    /*forceDestination*/ false);

                AI_VALUE(LastMovement&, "last movement")
                    .Set(mapId, destX, destY, destZ, bot->GetOrientation(), priority);
                ClearIdleState();
                return true;
            }
        }
    }
    // end unified transport handling

    bool moved = false;
    if (!target.empty())
    {
        moved = Follow(AI_VALUE(Unit*, target));
    }
    else
    {
        WorldLocation loc = formation->GetLocation();
        if (Formation::IsNullLocation(loc) || loc.GetMapId() == MAPID_INVALID)
            return false;

        MovementPriority priority = botAI->GetState() == BOT_STATE_COMBAT ? MovementPriority::MOVEMENT_COMBAT : MovementPriority::MOVEMENT_NORMAL;
        float const x = loc.GetPositionX();
        float const y = loc.GetPositionY();
        float const z = loc.GetPositionZ();

        // A far spot uses MoveTo and the travel graph. A near spot with no mesh path is refused, because the
        // engine then moves the bot in a straight line through the terrain.
        bool const walking = loc.GetMapId() == bot->GetMapId() && !bot->IsFlying() && !bot->isSwimming() &&
                             !bot->GetVehicle() && !bot->GetTransport();
        if (walking && bot->GetExactDist(x, y, z) > sPlayerbotAIConfig.SightDistance)
            moved = MoveTo(loc.GetMapId(), x, y, z, false, false, false, false, priority, true);
        else if (!IsMoveAccepted(x, y, z, priority))
            moved = false;
        else if (walking && !HasGroundPath("formation", x, y, z))
            moved = false;
        else
            moved = MoveTo(loc.GetMapId(), x, y, z, false, false, false, true, priority, true);

        if (moved)
            LogMoveSpline("formation", botAI->GetMaster());
    }

    // This section has been commented out because it was forcing the pet to
    // follow the bot on every "follow" action tick, overriding any attack or
    // stay commands that might have been issued by the player.
    // if (Pet* pet = bot->GetPet())
    // {
    //     botAI->PetFollow();
    // }
    // if (moved)
    // botAI->SetNextCheckDelay(sPlayerbotAIConfig.ReactDelay);

    return moved;
}

bool FollowAction::isUseful()
{
    // move from group takes priority over follow as it's added and removed automatically
    // (without removing/adding follow)
    if (botAI->HasStrategy("move from group", BOT_STATE_COMBAT) ||
        botAI->HasStrategy("move from group", BOT_STATE_NON_COMBAT))
        return false;

    if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) != nullptr)
        return false;

    LastMovement& lastMovement = AI_VALUE(LastMovement&, "last movement");
    if (lastMovement.FollowHoldUntil)
    {
        Player* master = botAI->GetMaster();
        bool const masterArrived = master && master->IsInWorld() && master->GetMapId() == bot->GetMapId() &&
                                   bot->GetDistance(master) <= sPlayerbotAIConfig.SightDistance;
        if (!masterArrived && time(nullptr) < lastMovement.FollowHoldUntil)
            return false;

        lastMovement.FollowHoldUntil = 0;
    }

    Formation* formation = AI_VALUE(Formation*, "formation");
    if (!formation)
        return false;

    std::string const target = formation->GetTargetName();

    Unit* fTarget = nullptr;
    if (!target.empty())
        fTarget = AI_VALUE(Unit*, target);
    else if (botAI->GetMaster())
        fTarget = botAI->GetMaster();
    else
        fTarget = AI_VALUE(Unit*, "group leader");

    if (fTarget)
    {
        if (fTarget->HasUnitState(UNIT_STATE_IN_FLIGHT))
            return false;

        if (!CanDeadFollow(fTarget))
            return false;

        if (fTarget->GetGUID() == bot->GetGUID())
            return false;
    }

    Player* master = botAI->GetMaster();
    if (master && master->IsInWorld() && master->GetMapId() == bot->GetMapId())
    {
        Transport* const masterRide = master->GetTransport();
        Transport* const botRide = bot->GetTransport();
        if (masterRide != botRide)
        {
            if (IsLift(botRide))
                return true;

            if (botRide && !botRide->IsStaticTransport() && !IsRouteRide(botRide))
                return true;

            if (IsLift(masterRide) && bot->GetExactDist2d(GetLiftFloor(masterRide)) < LIFT_FOLLOW_RANGE)
                return true;
        }
    }

    float distance = 0.f;
    if (!target.empty())
    {
        distance = AI_VALUE2(float, "distance", target);
    }
    else
    {
        WorldLocation loc = formation->GetLocation();
        if (Formation::IsNullLocation(loc) || bot->GetMapId() != loc.GetMapId())
            return false;

        distance = bot->GetDistance(loc.GetPositionX(), loc.GetPositionY(), loc.GetPositionZ());
    }
    if (botAI->HasStrategy("master fishing", BOT_STATE_NON_COMBAT))
        return ServerFacade::instance().IsDistanceGreaterThan(distance, sPlayerbotAIConfig.FishingDistanceFromMaster);

    return ServerFacade::instance().IsDistanceGreaterThan(distance, formation->GetMaxDistance());
}

bool FollowAction::CanDeadFollow(Unit* target)
{
    // In battleground, wait for spirit healer
    if (bot->InBattleground() && !bot->IsAlive())
        return false;

    // Move to corpse when dead and player is alive or not a ghost.
    if (!bot->IsAlive() && (target->IsAlive() || !target->HasFlag(PLAYER_FLAGS, PLAYER_FLAGS_GHOST)))
        return false;

    return true;
}
