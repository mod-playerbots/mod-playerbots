/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 *
 * Elements of the Movement funnel (MoveTo2, ResolveMovePath, DispatchMovement, WaitForTransport, HandleSpecialMovement,
 * FollowOnTransport and the transport boarding helpers) ported from the CMaNGOS playerbots project
 * (https://github.com/cmangos/playerbots), GPL v2, with modifications for AzerothCore.
 * Original authors:
 *   Sebastiaan Keek (mostlikely4r) <sebastiaan.keek@gmail.com>
 *   celguar <celguar@gmail.com>
 *   David Parra Ausina (davidonete/Flekz) <davidparraausina@gmail.com>
 */

#include "MovementActions.h"

#include "AreaDefines.h"
#include "Corpse.h"
#include "DisableMgr.h"
#include "EncounterHelpers.h"
#include "Event.h"
#include "FleeManager.h"
#include "G3D/Vector3.h"
#include "GameObject.h"
#include "GameObjectModel.h"
#include "LastMovementValue.h"
#include "LootObjectStack.h"
#include "Map.h"
#include "ModelIgnoreFlags.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "MoveSplineInitArgs.h"
#include "MovementGenerator.h"
#include "ObjectDefines.h"
#include "ObjectGuid.h"
#include "PathGenerator.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotRepository.h"
#include "Playerbots.h"
#include "Position.h"
#include "PositionValue.h"
#include "Random.h"
#include "RandomPlayerbotMgr.h"
#include "ServerFacade.h"
#include "SharedDefines.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "Timer.h"
#include "Transport.h"
#include "TravelNode.h"
#include "Unit.h"
#include "Vehicle.h"
#include "WaypointMovementGenerator.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <sstream>
#include <string>

namespace
{
constexpr float MIN_MOVE_DISTANCE = 0.01f;
// The maximum distance from the pier of a dock to the mooring origin of its boat (Northspear: approximately 30y).
constexpr float TRANSPORT_BOARD_DISTANCE = 35.0f;

constexpr float TRANSPORT_DECK_INSET = 4.0f;
constexpr float TRANSPORT_STEP_ACROSS = 12.0f;
constexpr uint32 MOUNT_CHECK_INTERVAL_MS = 2000;
constexpr float BOARDING_STOP_RADIUS = 50.0f;
constexpr float RIDE_SPOT_MIN_DEPTH = 0.2f;
constexpr float RIDE_SPOT_MAX_DEPTH = 0.7f;
constexpr uint32 RIDE_SPOT_DRAWS = 8;
constexpr float RIDE_SPOT_CENTRE_CLEAR = 2.0f;
constexpr float LIFT_STOP_HEIGHT = 8.0f;
constexpr time_t FLIGHT_REFUSED_BAR_SECONDS = 300;
constexpr float LIFT_SEARCH_DISTANCE = 75.0f;
constexpr uint32 DARK_WATER_TARGET_KEEP_MS = 8000;
constexpr uint32 DARK_WATER_SEARCH_RETRY_MS = 10000;
constexpr uint32 DARK_WATER_BLOCKED_TARGETS = 4;
constexpr float DARK_WATER_STEP_LENGTH = 50.0f;
constexpr float DARK_WATER_STEP_REACHED = 5.0f;
constexpr float DARK_WATER_TARGET_SHIFT = 20.0f;
constexpr float DARK_WATER_TERRAIN_CLEARANCE = 2.0f;
constexpr float DARK_WATER_SAMPLE_STEP = 2.0f;
constexpr float DARK_WATER_PATH_PROGRESS_EPSILON = 0.5f;

// tan(50 degrees). Same cut as the navmesh's steep-ground tag, applied to the drop from the bot to a flee point.
constexpr float MAX_FLEE_DROP_RATIO = 1.1917536f;

bool IsSet(WorldPosition const& p) { return p.GetMapId() != MAPID_INVALID; }

void WalkStraight(Unit* unit, Position const& to)
{
    unit->AddUnitState(UNIT_STATE_IGNORE_PATHFINDING);
    unit->GetMotionMaster()->MovePoint(0, to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(), FORCED_MOVEMENT_NONE,
                                       0.0f, 0.0f, false, false);
}

bool IsTravelTransport(Unit* unit, Transport* transport)
{
    return transport && transport->IsMotionTransport() && unit->GetMap() && !unit->GetMap()->Instanceable();
}

bool GetHullHeight(Transport* transport, float x, float y, float refZ, float band, float& outZ)
{
    if (!transport->m_model)
        return false;

    G3D::Ray const ray(G3D::Vector3(x, y, refZ + band), G3D::Vector3(0.0f, 0.0f, -1.0f));
    float dist = 2.0f * band;
    if (!transport->m_model->intersectRay(ray, dist, false, transport->GetPhaseMask(), VMAP::ModelIgnoreFlags::Nothing))
        return false;

    outZ = refZ + band - dist;
    return true;
}

bool FindLiftExit(Transport* lift, WorldPosition const& landing, float deckZ, Position& out)
{
    constexpr float LIFT_EXIT_MARGIN = 2.0f;
    constexpr float LIFT_EXIT_MAX = 20.0f;

    WorldPosition const liftFloor = TravelNodeMap::GetLiftFloor(lift->GetEntry(), WorldPosition(lift));
    float const cx = liftFloor.GetPositionX();
    float const cy = liftFloor.GetPositionY();
    float const dx = landing.GetPositionX() - cx;
    float const dy = landing.GetPositionY() - cy;
    float const len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.5f)
        return false;

    for (float d = 0.5f; d <= LIFT_EXIT_MAX; d += 0.5f)
    {
        float hullZ;
        if (GetHullHeight(lift, cx + dx / len * d, cy + dy / len * d, deckZ, 2.0f, hullZ))
            continue;

        float const x = cx + dx / len * (d + LIFT_EXIT_MARGIN);
        float const y = cy + dy / len * (d + LIFT_EXIT_MARGIN);
        float const ground = lift->GetMap()->GetHeight(lift->GetPhaseMask(), x, y, deckZ + 2.0f, true, 6.0f);
        out.Relocate(x, y, ground > INVALID_HEIGHT ? ground : deckZ);
        return true;
    }

    return false;
}

WorldPosition GetLiftExitTarget(Transport* lift, TravelPath const& path, float deckZ, WorldPosition const& fallback)
{
    bool rode = false;
    for (PathNodePoint const& p : path.GetPathRef())
    {
        if (p.type == PathNodeType::NODE_TRANSPORT && p.entry == lift->GetEntry())
        {
            rode = true;
            continue;
        }

        if (!rode || !p.isWalkable() || p.point.GetMapId() != lift->GetMapId())
            continue;

        if (std::fabs(p.point.GetPositionZ() - deckZ) > LIFT_STOP_HEIGHT)
            return fallback;

        float const dist = TravelNodeMap::GetLiftFloor(lift->GetEntry(), WorldPosition(lift))
                               .GetExactDist2d(p.point.GetPositionX(), p.point.GetPositionY());
        if (dist > TRANSPORT_BOARD_DISTANCE)
            return fallback;

        if (dist >= 1.0f)
            return p.point;
    }

    return fallback;
}

bool FindDeckPoint(Transport* transport, float towardX, float towardY, float refZ, Position& out, float turn = 0.0f,
                   float depth = 1.0f)
{
    float const cx = transport->GetPositionX();
    float const cy = transport->GetPositionY();
    float const dx = towardX - cx;
    float const dy = towardY - cy;
    float const len = std::sqrt(dx * dx + dy * dy);
    if (len < 1.0f)
        return false;

    constexpr float STEP = 0.5f;
    float const ux = (dx * std::cos(turn) - dy * std::sin(turn)) / len;
    float const uy = (dx * std::sin(turn) + dy * std::cos(turn)) / len;
    int32 const steps = std::min<int32>(static_cast<int32>(len / STEP), 80);
    float edge = -1.0f;
    for (int32 i = 0; i <= steps; ++i)
    {
        float const d = i * STEP;
        float z;
        if (GetHullHeight(transport, cx + ux * d, cy + uy * d, refZ, 3.0f, z))
            edge = d;
    }

    if (edge < 0.0f)
        return false;

    float const d = std::max(0.0f, std::min(edge - TRANSPORT_DECK_INSET, edge * depth));
    float const x = cx + ux * d;
    float const y = cy + uy * d;
    float z;
    if (!GetHullHeight(transport, x, y, refZ, 3.0f, z))
        return false;

    out.Relocate(x, y, z + 0.1f);
    return true;
}

bool IsDeckWalkClear(Transport* transport, Position const& from, Position const& to)
{
    if (!transport->m_model)
        return true;

    G3D::Vector3 const start(from.GetPositionX(), from.GetPositionY(), from.GetPositionZ() + 1.0f);
    G3D::Vector3 const end(to.GetPositionX(), to.GetPositionY(), to.GetPositionZ() + 1.0f);
    float dist = (end - start).length();
    if (dist < 0.1f)
        return true;

    G3D::Ray const ray(start, (end - start) / dist);
    return !transport->m_model->intersectRay(ray, dist, true, transport->GetPhaseMask(),
                                             VMAP::ModelIgnoreFlags::Nothing);
}

bool FindMeshEnd(Unit* mover, float fromX, float fromY, float fromZ, Position const& dest, Position& out)
{
    bool const ignoring = mover->HasUnitState(UNIT_STATE_IGNORE_PATHFINDING);
    if (ignoring)
        mover->ClearUnitState(UNIT_STATE_IGNORE_PATHFINDING);

    PathGenerator path(mover);
    bool const built =
        path.CalculatePath(fromX, fromY, fromZ, dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), false);

    if (ignoring)
        mover->AddUnitState(UNIT_STATE_IGNORE_PATHFINDING);

    if (!built)
        return false;

    PathType const type = path.GetPathType();
    if (!(type & (PATHFIND_NORMAL | PATHFIND_INCOMPLETE)) || (type & (PATHFIND_NOT_USING_PATH | PATHFIND_NOPATH)))
        return false;

    G3D::Vector3 const& end = path.GetActualEndPosition();
    out.Relocate(end.x, end.y, end.z);
    return true;
}

bool FindDockEdge(Unit* mover, Position const& dock, Position const& deck, Position& out)
{
    if (FindMeshEnd(mover, dock.GetPositionX(), dock.GetPositionY(), dock.GetPositionZ(), deck, out) &&
        out.GetPositionZ() >= dock.GetPositionZ() - 2.0f)
        return true;

    if (dock.GetExactDist2d(deck.GetPositionX(), deck.GetPositionY()) > TRANSPORT_STEP_ACROSS ||
        std::fabs(dock.GetPositionZ() - deck.GetPositionZ()) > 3.0f)
        return false;

    out.Relocate(dock.GetPositionX(), dock.GetPositionY(), dock.GetPositionZ());
    return true;
}
}

MovementAction::MovementAction(PlayerbotAI* botAI, std::string const name) : Action(botAI, name)
{
    bot = botAI->GetBot();
}

// Sends a "[M] / method / generator / status / distance / target" trace line to the master
// as a whisper when the "debug move" strategy is active.
void MovementAction::EmitDebugMove(char const* method, char const* generator, float x, float y, float z,
                                   char const* extra)
{
    if (!botAI->HasStrategy("debug move", BOT_STATE_NON_COMBAT))
        return;

    auto resolveName = [&](ObjectGuid guid) -> std::string
    {
        if (!guid)
            return "";
        if (WorldObject* obj = botAI->GetWorldObject(guid))
            return obj->GetName();
        return "";
    };

    NewRpgInfo& info = botAI->rpgInfo;
    NewRpgStatus status = info.GetStatus();
    bool const inCombat = botAI->GetState() == BOT_STATE_COMBAT;
    char const* statusName = inCombat ? "combat" : NewRpgInfo::StatusName(status);

    // In combat, show the enemy, because the old RPG goal is not related to the fight.
    std::string targetName;
    if (inCombat)
    {
        Unit* current = *botAI->GetAiObjectContext()->GetValue<Unit*>("current target");
        Unit* enemyPlayer = *botAI->GetAiObjectContext()->GetValue<Unit*>("enemy player target");
        Unit* enemy = current ? current : enemyPlayer;
        if (enemy)
            targetName = std::string("vs:") + enemy->GetName();
    }
    else switch (status)
    {
        case RPG_DO_QUEST:
            if (auto* data = std::get_if<NewRpgInfo::DoQuest>(&info.data))
            {
                if (data->quest)
                {
                    bool turnIn = data->questId &&
                        bot->GetQuestStatus(data->questId) == QUEST_STATUS_COMPLETE;
                    if (turnIn)
                    {
                        std::ostringstream t;
                        t << "turn-in:" << data->quest->GetTitle() << "(" << data->questId << ")";
                        targetName = t.str();
                    }
                    else
                    {
                        Quest const* q = data->quest;
                        std::string goal;
                        // The map can have no entry while the bot accepts or turns in a quest.
                        auto const questStatusItr = bot->getQuestStatusMap().find(data->questId);
                        if (questStatusItr != bot->getQuestStatusMap().end())
                        {
                            QuestStatusData const& qs = questStatusItr->second;
                            for (int i = 0; i < QUEST_OBJECTIVES_COUNT; ++i)
                            {
                                int32 entry = q->RequiredNpcOrGo[i];
                                if (entry != 0 && qs.CreatureOrGOCount[i] < q->RequiredNpcOrGoCount[i])
                                {
                                    if (entry > 0)
                                    {
                                        if (CreatureTemplate const* ct = sObjectMgr->GetCreatureTemplate(entry))
                                            goal = "mob:" + ct->Name;
                                    }
                                    else
                                    {
                                        if (GameObjectTemplate const* gt = sObjectMgr->GetGameObjectTemplate(-entry))
                                            goal = "go:" + gt->name;
                                    }
                                    break;
                                }
                                uint32 item = q->RequiredItemId[i];
                                if (item && bot->GetItemCount(item, true) < q->RequiredItemCount[i])
                                {
                                    if (ItemTemplate const* it = sObjectMgr->GetItemTemplate(item))
                                        goal = "item:" + it->Name1;
                                    break;
                                }
                            }
                        }
                        if (goal.empty())
                        {
                            std::ostringstream t;
                            t << "quest:" << q->GetTitle() << "(" << data->questId << ")";
                            goal = t.str();
                        }
                        targetName = goal;
                    }
                }
            }
            break;
        case RPG_WANDER_NPC:
            if (auto* data = std::get_if<NewRpgInfo::WanderNpc>(&info.data))
            {
                std::string n = resolveName(data->npcOrGo);
                if (!n.empty())
                    targetName = "npc:" + n;
            }
            break;
        case RPG_TRAVEL_FLIGHT:
            if (auto* data = std::get_if<NewRpgInfo::TravelFlight>(&info.data))
            {
                if (CreatureTemplate const* ct = sObjectMgr->GetCreatureTemplate(data->flightMasterEntry))
                    targetName = "flightmaster:" + ct->Name;
            }
            break;
        case RPG_GO_GRIND: targetName = "grind-pos"; break;
        case RPG_GO_CAMP: targetName = "camp-pos"; break;
        case RPG_WANDER_RANDOM: targetName = "wander-random"; break;
        default: break;
    }

    // Use '/' as the separator, not '|'. The pipe is the WoW chat escape character (colors and
    // links), and the client shows no text after it.
    float dis = bot->GetExactDist(x, y, z);
    std::ostringstream out;
    out << "[M] / " << method
        << " / " << (generator && *generator ? generator : "-")
        << " / " << statusName
        << " / " << std::fixed << std::setprecision(2) << dis << " yard"
        << " / " << (targetName.empty() ? "-" : targetName.c_str());
    if (extra && *extra)
        out << " / " << extra;
    botAI->TellMasterNoFacing(out);
}

// Spawns a temporary creature at the point as a visual waypoint marker (a debug aid).
void MovementAction::CreateWp(Player* wpOwner, float x, float y, float z, float o, uint32 entry, bool important)
{
    float dist = wpOwner->GetDistance(x, y, z);
    float delay = IN_MILLISECONDS * dist / wpOwner->GetSpeed(MOVE_RUN) + sPlayerbotAIConfig.ReactDelay;

    Creature* wpCreature = wpOwner->SummonCreature(entry, x, y, z - 1, o, TEMPSUMMON_TIMED_DESPAWN, delay);
    botAI->GetBot()->AddAura(246, wpCreature);

    if (!important)
        wpCreature->SetObjectScale(0.5f);
}

bool MovementAction::JumpTo(uint32 mapId, float x, float y, float z, MovementPriority priority)
{
    UpdateMovementState();
    if (!IsMovingAllowed())
        return false;

    if (IsDuplicateMove(x, y, z))
        return false;

    float speed = std::max(bot->GetSpeed(MOVE_RUN), 0.1f);
    MotionMaster& mm = *bot->GetMotionMaster();
    mm.Clear();
    mm.MoveJump(x, y, z, speed, speed, 1);
    AI_VALUE(LastMovement&, "last movement")
        .Set(mapId, x, y, z, bot->GetOrientation(), priority);
    float const flightMs = IN_MILLISECONDS * bot->GetExactDist(x, y, z) / speed;
    SetNextMovementDelay(std::min(flightMs, (float)sPlayerbotAIConfig.MaxWaitForMove), priority);
    return true;
}

bool MovementAction::MoveNear(uint32 mapId, float x, float y, float z, float distance, MovementPriority priority)
{
    float angle = GetFollowAngle();
    EmitDebugMove("MoveNear", "mmap", x, y, z);
    return MoveTo(mapId, x + cos(angle) * distance, y + sin(angle) * distance, z, false, false, false, false, priority);
}

bool MovementAction::MoveNear(WorldObject* target, float distance, MovementPriority priority)
{
    if (!target)
        return false;

    UpdateMovementState();
    if (!IsMovingAllowed() || !CanOverrideMovement(priority))
        return false;

    float const followAngle = GetFollowAngle();
    float const followRange = botAI->GetRange("follow");

    for (float angle = followAngle; angle <= followAngle + static_cast<float>(2 * M_PI);
         angle += static_cast<float>(M_PI / 4.f))
    {
        // GetNearPoint snaps to walkable terrain. A raw cos/sin offset can put the bot in a wall or on a ledge.
        float x = target->GetPositionX();
        float y = target->GetPositionY();
        float z = target->GetPositionZ();
        float const dist = distance + target->GetObjectSize();
        target->GetNearPoint(bot, x, y, z, bot->GetObjectSize(),
                             std::min(dist, followRange), angle);

        // Do the LOS test at eye level (the collision height above the feet), and ignore M2
        // models. Large M2 trees and canopies can block the test when the bot can walk to the spot.
        if (!bot->IsWithinLOS(x, y, z + bot->GetCollisionHeight(),
                              VMAP::ModelIgnoreFlags::M2))
            continue;

        bool moved = MoveTo(target->GetMapId(), x, y, z, false, false, false, false, priority);
        if (moved)
            return true;
    }

    return false;
}

// Moves toward the target along an mmap path. A ranged bot stops at the first path
// point that has line of sight to the target. It does not walk the full distance.
bool MovementAction::MoveToLOS(WorldObject* target, bool ranged)
{
    if (!target)
        return false;

    float x = target->GetPositionX();
    float y = target->GetPositionY();
    float z = target->GetPositionZ();
    EmitDebugMove("MoveToLOS", "mmap", x, y, z);

    // Use standard PathGenerator to find a route.
    PathResult path = GeneratePath(x, y, z, DEFAULT_PATH_ACCEPT_MASK, false);
    if (!path.reachable)
        return false;

    if (!ranged)
        return MoveTo((Unit*)target, target->GetCombatReach());

    float dist = FLT_MAX;
    PositionInfo dest;

    if (!path.points.empty())
    {
        for (auto& point : path.points)
        {
            if (botAI->HasStrategy("debug move", BOT_STATE_NON_COMBAT))
                CreateWp(bot, point.x, point.y, point.z, 0.0, 2334);

            float distPoint = target->GetDistance(point.x, point.y, point.z);
            if (distPoint < dist && target->IsWithinLOS(point.x, point.y, point.z + bot->GetCollisionHeight()))
            {
                dist = distPoint;
                dest.Set(point.x, point.y, point.z, target->GetMapId());

                if (ranged)
                    break;
            }
        }
    }

    if (dest.isSet())
        return MoveTo(dest.mapId, dest.x, dest.y, dest.z);
    else
        botAI->TellError("All paths not in LOS");

    return false;
}

// Stages 1-4 of the design in MovementActions.h.
bool MovementAction::MoveTo(uint32 mapId, float x, float y, float z, bool idle, bool react, bool normal_only,
                            bool exact_waypoint, MovementPriority priority, [[maybe_unused]] bool lessDelay,
                            bool backwards, bool ignoreEnemyTargets)
{
    UpdateMovementState();
    if (!IsMovingAllowed()) // 1. CAN THE BOT MOVE?
        return false;

    // 2. Check if the bot has vehicle control.
    Unit* mover = bot;
    bool const isVehiclePassenger = bot->GetVehicle() != nullptr;
    if (isVehiclePassenger)
    {
        Vehicle* vehicle = bot->GetVehicle();
        VehicleSeatEntry const* seat = vehicle->GetSeatForPassenger(bot);
        if (!seat || !seat->CanControl())
            return false;
        mover = vehicle->GetBase();
    }

    // 3. Check if the movement action is permitted.
    if (!IsMoveAccepted(x, y, z, priority))
        return false;

    bool generatePath = !bot->IsFlying() && !bot->isSwimming();
    if (isVehiclePassenger)
        generatePath = !mover->CanFly();

    bool const disableMoveSplinePath =
        sPlayerbotAIConfig.DisableMoveSplinePath >= 2 ||
        (sPlayerbotAIConfig.DisableMoveSplinePath == 1 && bot->InBattleground());

    // 4. Bypass the path funnel for exact waypoints and the other exact moves.
    if (exact_waypoint || disableMoveSplinePath || !generatePath || backwards || isVehiclePassenger)
    {
        float distance = mover->GetExactDist(x, y, z);
        if (distance > MIN_MOVE_DISTANCE)
        {
            if (!mover->IsStandState())
                mover->SetStandState(UNIT_STAND_STATE_STAND);

            DoMovePoint(mover, x, y, z, generatePath, backwards);
            AI_VALUE(LastMovement&, "last movement")
                .Set(mapId, x, y, z, bot->GetOrientation(), priority);
            return true;
        }
        return false;
    }

    return MoveTo2(WorldPosition(mapId, x, y, z),
                   idle, react, ignoreEnemyTargets, priority, lessDelay, normal_only);
}

bool MovementAction::MoveToValidatedPath(Movement::PointsArray const& path, MovementPriority priority)
{
    if (path.size() < 2)
        return false;

    UpdateMovementState();
    if (!IsMovingAllowed())
        return false;

    G3D::Vector3 const& destination = path.back();
    if (bot->GetExactDist(destination.x, destination.y, destination.z) <= MIN_MOVE_DISTANCE ||
        !IsMoveAccepted(destination.x, destination.y, destination.z, priority))
        return false;

    bot->ClearEmoteState();
    if (!bot->IsStandState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);

    MotionMaster* mm = bot->GetMotionMaster();
    if (!mm)
        return false;

    bool const disableMoveSplinePath = sPlayerbotAIConfig.DisableMoveSplinePath >= 2 ||
                                       (sPlayerbotAIConfig.DisableMoveSplinePath == 1 && bot->InBattleground());

    mm->Clear();
    if (disableMoveSplinePath)
    {
        // PointMovementGenerator with generatePath=true rebuilds the validated PathGenerator
        // route and keeps a multi-point result as a precomputed path.
        mm->MovePoint(0, destination.x, destination.y, destination.z, FORCED_MOVEMENT_NONE, 0.0f, 0.0f,
                      /*generatePath*/ true, /*forceDestination*/ false);
    }
    else
    {
        Movement::PointsArray submitted = path;
        submitted.front() = G3D::Vector3(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        if (submitted.size() == 2)
        {
            G3D::Vector3 const middle = (submitted.front() + submitted.back()) * 0.5f;
            submitted.insert(submitted.begin() + 1, middle);
        }

        // EscortMovementGenerator preserves a path with more than two points on a speed change.
        mm->MoveSplinePath(&submitted, FORCED_MOVEMENT_NONE);
    }

    AI_VALUE(LastMovement&, "last movement")
        .Set(bot->GetMapId(), destination.x, destination.y, destination.z, bot->GetOrientation(), priority);
    return true;
}

bool MovementAction::MoveTo(WorldObject* target, float distance, MovementPriority priority)
{
    if (!IsMovingAllowed(target))
        return false;

    float bx = bot->GetPositionX();
    float by = bot->GetPositionY();
    float bz = bot->GetPositionZ();

    float tz = target->GetPositionZ();

    float distanceToTarget = bot->GetDistance(target);
    float angle = bot->GetAngle(target);
    float needToGo = distanceToTarget - distance;

    float maxDistance = sPlayerbotAIConfig.SpellDistance;
    if (needToGo > 0 && needToGo > maxDistance)
        needToGo = maxDistance;
    else if (needToGo < 0 && needToGo < -maxDistance)
        needToGo = -maxDistance;

    float dx = cos(angle) * needToGo + bx;
    float dy = sin(angle) * needToGo + by;
    // Start from a seed Z between bot and target, then clamp to the
    // terrain under (dx,dy). Linear interpolation alone ignores hills
    // between the two units and fed PointMovementGenerator a Z that
    // could be well above/below ground, triggering straight-line
    // fallbacks through walls.
    float dz;
    if (distanceToTarget > CONTACT_DISTANCE)
        dz = bz + (tz - bz) * (needToGo / distanceToTarget);
    else
        dz = tz;
    bot->UpdateAllowedPositionZ(dx, dy, dz);
    return MoveTo(target->GetMapId(), dx, dy, dz, false, false, false, false, priority);
}

// Moves into attack range of a combat target that can move. It predicts the position of the
// target, finds a path, and shortens it, so two units that move to each other do not overshoot.
bool MovementAction::ReachCombatTo(Unit* target, float distance)
{
    if (!IsMovingAllowed(target))
        return false;

    float tx = target->GetPositionX();
    float ty = target->GetPositionY();
    float tz = target->GetPositionZ();

    float targetOrientation = target->GetOrientation();

    float deltaAngle = Position::NormalizeOrientation(targetOrientation - target->GetAngle(bot));
    if (deltaAngle > M_PI)
        deltaAngle -= 2.0f * M_PI;  // -PI..PI
    // if target is moving forward and moving far away, predict the position
    bool behind = fabs(deltaAngle) > M_PI_2;
    if (target->HasUnitMovementFlag(MOVEMENTFLAG_FORWARD) && behind)
    {
        float predictDis = std::min(3.0f, target->GetObjectSize() * 2);
        tx += cos(target->GetOrientation()) * predictDis;
        ty += sin(target->GetOrientation()) * predictDis;
        if (!target->GetMap()->CheckCollisionAndGetValidCoords(target, target->GetPositionX(), target->GetPositionY(),
                                                               target->GetPositionZ(), tx, ty, tz))
        {
            tx = target->GetPositionX();
            ty = target->GetPositionY();
            tz = target->GetPositionZ();
        }
    }
    float combatDistance = bot->GetCombatReach() + target->GetCombatReach();
    distance += combatDistance;

    if (bot->GetExactDist(tx, ty, tz) <= distance)
        return false;

    PathGenerator path(bot);
    path.CalculatePath(tx, ty, tz, false);
    PathType type = path.GetPathType();
    int typeOk = PATHFIND_NORMAL | PATHFIND_INCOMPLETE | PATHFIND_SHORTCUT;
    if (!(type & typeOk))
        return false;
    float shortenTo = distance;

    // Avoid walking too far when moving towards each other
    float disToGo = bot->GetExactDist(tx, ty, tz) - distance;
    if (disToGo >= 6.0f)
        shortenTo = disToGo / 2 + distance;

    path.ShortenPathUntilDist(G3D::Vector3(tx, ty, tz), shortenTo);
    G3D::Vector3 endPos = path.GetPath().back();

    bool moved = MoveTo(target->GetMapId(), endPos.x, endPos.y, endPos.z, false, false, false, false,
                        MovementPriority::MOVEMENT_COMBAT, true, false, true);
    if (moved)
        EmitDebugMove("ReachCombatTo", "mmap", endPos.x, endPos.y, endPos.z);
    return moved;
}

// Gives each group member its own follow angle, so that the bots spread out around the master.
float MovementAction::GetFollowAngle()
{
    Player* master = GetMaster();
    Group* group = master ? master->GetGroup() : bot->GetGroup();
    if (!group)
        return 0.0f;

    // Prevent bots with orphaned raid groups from dividing by 0, which freezes the server.
    uint32 memberCount = group->GetMembersCount();
    if (memberCount <= 1)
        return 0.0f;

    uint32 index = 1;
    for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
    {
        if (ref->GetSource() == master)
            continue;

        if (ref->GetSource() == bot)
            return 2 * M_PI / (memberCount - 1) * index;

        ++index;
    }

    return 0;
}

bool MovementAction::IsMovingAllowed(WorldObject* target)
{
    if (!target)
        return false;

    if (bot->GetMapId() != target->GetMapId())
        return false;

    return IsMovingAllowed();
}

// The priority check for a new move request. While the bot moves, the request needs an equal or
// higher priority. Only a higher priority stops a hold (SetNextMovementDelay).
bool MovementAction::CanOverrideMovement(MovementPriority priority)
{
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    if (priority < lastMove.priority && bot->isMoving())
        return false;

    return !lastMove.IsHoldActive() || priority > lastMove.priority;
}

bool MovementAction::IsMoveAccepted(float x, float y, float z, MovementPriority priority)
{
    return CanOverrideMovement(priority) && !IsDuplicateMove(x, y, z);
}

bool MovementAction::IsWaitingForLastMove(MovementPriority priority)
{
    return !CanOverrideMovement(priority);
}

bool MovementAction::IsDuplicateMove(float x, float y, float z)
{
    LastMovement& lastMove = *context->GetValue<LastMovement&>("last movement");

    // A duplicate is a request for the same destination in the MaxWaitForMove period.
    if (getMSTime() - lastMove.msTime > sPlayerbotAIConfig.MaxWaitForMove ||
        lastMove.lastMoveShort.GetExactDist(x, y, z) > MIN_MOVE_DISTANCE)
        return false;

    return true;
}

// True while the cached path has a transport boarding point near the bot. Then the bot
// is at the dock (or must be there) and waits for its ship.
bool MovementAction::IsHoldingAtDockWait() const
{
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    WorldPosition botPos(bot);
    for (PathNodePoint const& p : lastMove.lastPath.GetPathRef())
    {
        if (p.type == PathNodeType::NODE_TRANSPORT && p.entry &&
            p.entry != lastMove.lastCompletedTransportEntry &&
            p.point.GetMapId() == botPos.GetMapId() &&
            botPos.distance(p.point) < sPlayerbotAIConfig.ReactDistance * 2.0f)
        {
            return true;
        }
    }
    return false;
}

bool MovementAction::IsTravelRide(Transport* transport)
{
    if (IsTravelTransport(bot, transport))
        return true;

    return transport && transport->IsStaticTransport() &&
           AI_VALUE(LastMovement&, "last movement").lastTransportEntry == transport->GetEntry();
}

bool MovementAction::IsMovingAllowed()
{
    if (IsTravelRide(bot->GetTransport()))
        return false;

    return botAI->CanMove();
}

bool MovementAction::Follow(Unit* target, float distance)
{
    return Follow(target, distance, GetFollowAngle());
}

// Keeps the swim, water-walk, and fly movement flags in sync with the area of the bot (and
// the state of its master). It sends an update only when a flag changed.
void MovementAction::UpdateMovementState()
{
    const bool isCurrentlyRestricted =  // rooted, feared, frozen, polymorphed, and so on
        bot->HasUnitState(UNIT_STATE_LOST_CONTROL) || bot->IsRooted() || bot->isFrozen() || bot->IsPolymorphed();

    // Do not change the movement flags while movement is restricted.
    if (!isCurrentlyRestricted && bot->IsAlive())
    {
        // state flags
        const auto master = botAI ? botAI->GetMaster() : nullptr;
        const auto liquidState = bot->GetLiquidData().Status;
        const float gZ = bot->GetMapWaterOrGroundLevel(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        const bool onGroundZ = bot->GetPositionZ() < gZ + 1.f;
        const bool wantsSwim = liquidState == LIQUID_MAP_IN_WATER || liquidState == LIQUID_MAP_UNDER_WATER;
        const bool wantsFly = bot->HasIncreaseMountedFlightSpeedAura() || bot->HasFlyAura();
        const bool canWaterWalk = bot->HasWaterWalkAura();
        const bool isMasterFlying = master ? master->HasUnitMovementFlag(MOVEMENTFLAG_FLYING) : true;
        const bool isMasterSwimming = master ? master->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING) : true;
        const bool isFlying = bot->HasUnitMovementFlag(MOVEMENTFLAG_FLYING);
        const bool isSwimming = bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING);
        const bool isWaterWalking = bot->HasUnitMovementFlag(MOVEMENTFLAG_WATERWALKING);
        const bool hasGravityDisabled = bot->HasUnitMovementFlag(MOVEMENTFLAG_DISABLE_GRAVITY);
        bool movementFlagsUpdated = false;

        // handle water (fragile logic do not alter without testing every detail, animation and transition)
        if (liquidState != LIQUID_MAP_NO_WATER && !isFlying)
        {
            if (canWaterWalk && !isMasterSwimming && !isWaterWalking)
            {
                bot->SetSwim(false);
                bot->AddUnitMovementFlag(MOVEMENTFLAG_WATERWALKING);
                movementFlagsUpdated = true;
            }
            else if ((!canWaterWalk || isMasterSwimming) && isWaterWalking)
            {
                bot->RemoveUnitMovementFlag(MOVEMENTFLAG_WATERWALKING);
                if (wantsSwim)
                    bot->SetSwim(true);
                movementFlagsUpdated = true;
            }
            else if (!wantsSwim && isSwimming)
            {
                bot->SetSwim(false);
                movementFlagsUpdated = true;
            }
        }

        // reset when not around water while swimming or water walking
        if (liquidState == LIQUID_MAP_NO_WATER && (isSwimming || isWaterWalking))
        {
            bot->SetSwim(false);
            bot->RemoveUnitMovementFlag(MOVEMENTFLAG_WATERWALKING);
            movementFlagsUpdated = true;
        }

        // handle flying
        if (wantsFly && !isFlying && isMasterFlying)
        {
            bot->AddUnitMovementFlag(MOVEMENTFLAG_CAN_FLY);
            bot->AddUnitMovementFlag(MOVEMENTFLAG_DISABLE_GRAVITY);
            bot->AddUnitMovementFlag(MOVEMENTFLAG_FLYING);
            movementFlagsUpdated = true;
        }
        else if (!wantsFly && !isWaterWalking && (isFlying || hasGravityDisabled))
        {
            bot->RemoveUnitMovementFlag(MOVEMENTFLAG_CAN_FLY);
            bot->RemoveUnitMovementFlag(MOVEMENTFLAG_DISABLE_GRAVITY);
            bot->RemoveUnitMovementFlag(MOVEMENTFLAG_FLYING);
            movementFlagsUpdated = true;
        }
        else if (!isMasterFlying && isFlying && onGroundZ)
        {
            bot->RemoveUnitMovementFlag(MOVEMENTFLAG_CAN_FLY);
            bot->RemoveUnitMovementFlag(MOVEMENTFLAG_DISABLE_GRAVITY);
            bot->RemoveUnitMovementFlag(MOVEMENTFLAG_FLYING);
            movementFlagsUpdated = true;
        }

        // detect if movement/CC restrictions have been ended, refresh movement state for animations.
        if (wasMovementRestricted)
            movementFlagsUpdated = true;

        // movement flags should only be updated between state changes, if not it will break certain effects.
        if (movementFlagsUpdated)
            bot->SendMovementFlagUpdate();
    }

    // Save current state for the next check
    wasMovementRestricted = isCurrentlyRestricted;
}

// Follows the target. Before the engine MoveFollow starts, it handles a different transport,
// the corpse of a dead target, and a long distance to the target.
bool MovementAction::Follow(Unit* target, float distance, float angle)
{
    if (!target)
        return false;

    // A dark-water escape owns movement; follow/melee formation must not clear it.
    if (botAI->WaterEscape.Target != WorldPosition() && botAI->IsInDarkWater())
        return false;

    // Check if the target is on the same map and instance, and if it is in a teleport.
    if (!botAI->IsSafe(target))
        return MoveTo(target, distance);

    UpdateMovementState();

    // Do this before the distance check. If not, a bot near its master stops when the master boards a ship.
    if (FollowOnTransport(target))
        return true;

    if (!bot->InBattleground() &&
        ServerFacade::instance().IsDistanceLessOrEqualThan(ServerFacade::instance().GetDistance2d(bot, target),
                                                           sPlayerbotAIConfig.FollowDistance))
    {
        return false;
    }

    // Move to target corpse if alive.
    if (!target->IsAlive() && bot->IsAlive() && target->GetGUID().IsPlayer())
    {
        Player* pTarget = (Player*)target;

        Corpse* corpse = pTarget->GetCorpse();

        if (corpse)
        {
            WorldPosition botPos(bot);
            WorldPosition cPos(corpse);

            if (botPos.fDist(cPos) > sPlayerbotAIConfig.SpellDistance)
                return MoveTo(cPos.GetMapId(), cPos.GetPositionX(), cPos.GetPositionY(), cPos.GetPositionZ());
        }
    }

    if (ServerFacade::instance().IsDistanceGreaterOrEqualThan(ServerFacade::instance().GetDistance2d(bot, target),
                                                    sPlayerbotAIConfig.SightDistance))
    {
        EmitDebugMove("Follow", "mmap", target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());

        if (target->GetGUID().IsPlayer())
        {
            Player* pTarget = (Player*)target;

            PlayerbotAI* targetBotAI = GET_PLAYERBOT_AI(pTarget);
            if (targetBotAI)  // Try to move to where the bot is going if it is closer and in the same direction.
            {
                WorldPosition botPos(bot);
                WorldPosition tarPos(target);
                WorldPosition longMove =
                    targetBotAI->GetAiObjectContext()->GetValue<WorldPosition>("last long move")->Get();

                if (longMove)
                {
                    float lDist = botPos.fDist(longMove);
                    float tDist = botPos.fDist(tarPos);
                    float ang = botPos.getAngleBetween(tarPos, longMove);
                    if ((lDist * 1.5 < tDist && ang < static_cast<float>(M_PI) / 2) ||
                        target->HasUnitState(UNIT_STATE_IN_FLIGHT))
                    {
                        return MoveTo(longMove.GetMapId(), longMove.GetPositionX(), longMove.GetPositionY(), longMove.GetPositionZ());
                    }
                }
            }
            else
            {
                if (pTarget->HasUnitState(UNIT_STATE_IN_FLIGHT))  // Move to where the player is flying to.
                {
                    TaxiPathNodeList const& tMap =
                        static_cast<FlightPathMovementGenerator*>(pTarget->GetMotionMaster()->top())->GetPath();
                    if (!tMap.empty())
                    {
                        auto tEnd = tMap.back();
                        if (tEnd)
                            return MoveTo(tEnd->mapid, tEnd->x, tEnd->y, tEnd->z);
                    }
                }
            }
        }

        if (!target->HasUnitState(UNIT_STATE_IN_FLIGHT))
            return MoveTo(target, sPlayerbotAIConfig.FollowDistance);
    }

    if (ServerFacade::instance().IsDistanceLessOrEqualThan(ServerFacade::instance().GetDistance2d(bot, target),
                                                 sPlayerbotAIConfig.FollowDistance))
    {
        return false;
    }

    if (target->IsFriendlyTo(bot) && bot->IsMounted() && AI_VALUE(GuidVector, "all targets").empty())
        distance += angle;

    if (!bot->InBattleground() && ServerFacade::instance().IsDistanceLessOrEqualThan(ServerFacade::instance().GetDistance2d(bot, target),
                                                                           sPlayerbotAIConfig.FollowDistance))
    {
        return false;
    }

    bot->HandleEmoteCommand(0);

    if (!bot->IsStandState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);

    bot->CastStop();

    ClearIdleState();

    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE)
    {
        Unit* currentTarget = ServerFacade::instance().GetChaseTarget(bot);
        if (currentTarget && currentTarget->GetGUID() == target->GetGUID())
        {
            LogMoveSpline("follow", target);
            return false;
        }
    }

    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE)
        bot->GetMotionMaster()->Clear();

    EmitDebugMove("Follow", "follow", target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());
    bot->GetMotionMaster()->MoveFollow(target, distance, angle);

    if (sPlayerbotAIConfig.HasLog("bot_movement.csv"))
    {
        std::ostringstream out;
        out << sPlayerbotAIConfig.GetTimestampStr() << "," << bot->GetName() << "," << bot->GetMapId() << ","
            << bot->GetPositionX() << "," << bot->GetPositionY() << "," << bot->GetPositionZ() << ","
            << target->GetPositionX() << "," << target->GetPositionY() << "," << target->GetPositionZ() << ","
            << bot->GetExactDist(target) << ",0,0,0,follow,dispatch target=" << target->GetName();
        sPlayerbotAIConfig.Log("bot_movement.csv", out.str().c_str());
    }
    return true;
}

// Puts the bot on the same transport as the target. The bot leaves its transport (if it has
// one), moves to the target, and boards the transport of the target (if it has one).
bool MovementAction::FollowOnTransport(Unit* target)
{
    if (!target)
        return false;

    // NearTeleportTo on a vehicle passenger can desync the bot or drop it out of the vehicle.
    if (bot->GetVehicle() || target->GetVehicle())
        return false;

    bool const onDifferentTransports = bot->GetTransport() != target->GetTransport();
    if (!onDifferentTransports)
        return false;

    if (!ServerFacade::instance().IsDistanceLessOrEqualThan(
            ServerFacade::instance().GetDistance2d(bot, target),
            sPlayerbotAIConfig.SightDistance))
        return false;

    bot->StopMoving();

    bot->CastStop();

    // First, remove the bot fully from its transport. NearTeleportTo keeps the transport pointer. A bot
    // that is listed on one transport but points to a different one stays on the list when it logs out.
    ClearTransportState(nullptr);

    // Put the bot on the transport of the target. Move the bot to the target and attach it immediately.
    // Thus the passenger offset is the position of the target, not the position before the move.
    if (Transport* hisTransport = target->GetTransport())
    {
        bot->UpdatePosition(target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(),
                            bot->GetOrientation());
        hisTransport->AddPassenger(bot, true);
        bot->GetMotionMaster()->Clear();
        bot->SendMovementFlagUpdate();
        return true;
    }

    bot->NearTeleportTo(target->GetPositionX(),
                        target->GetPositionY(),
                        target->GetPositionZ(),
                        bot->GetOrientation());

    return true;
}

// Sets an explicit movement hold at the given priority (see the priority check in MoveTo).
void MovementAction::SetNextMovementDelay(float delayMillis, MovementPriority priority)
{
    AI_VALUE(LastMovement&, "last movement")
        .SetHold(delayMillis > 0.0f ? (uint32)delayMillis : 0, priority);
}

// Runs from the target to a safer group member (a tank if the bot has aggro, if not, a healer,
// a ranged member, or the master). If that fails, FleeManager finds open ground.
bool MovementAction::Flee(Unit* target)
{
    Player* master = GetMaster();
    if (!target)
        target = master;

    if (!target)
        return false;

    EmitDebugMove("Flee", "flee", target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());

    if (!IsMovingAllowed())
    {
        botAI->TellError("I am stuck while fleeing");
        return false;
    }

    bool foundFlee = false;
    time_t lastFlee = AI_VALUE(LastMovement&, "last movement").lastFlee;
    time_t now = time(0);
    uint32 fleeDelay = urand(2, sPlayerbotAIConfig.ReturnDelay / 1000);

    if (lastFlee)
    {
        if ((now - lastFlee) <= fleeDelay)
        {
            return false;
        }
    }

    Unit* currentVictim = target->CanHaveThreatList() ? target->GetThreatMgr().GetCurrentVictim() : target->GetVictim();
    if (currentVictim && currentVictim == bot)  // bot is target - try to flee to tank or master
    {
        if (Group* group = bot->GetGroup())
        {
            Unit* fleeTarget = nullptr;
            float fleeDistance = sPlayerbotAIConfig.SightDistance;

            for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
            {
                Player* player = gref->GetSource();
                if (!player || player == bot || !player->IsAlive())
                    continue;

                if (PlayerbotAI::IsTank(player))
                {
                    float distanceToTank = ServerFacade::instance().GetDistance2d(bot, player);
                    if (distanceToTank < fleeDistance)
                    {
                        fleeTarget = player;
                        fleeDistance = distanceToTank;
                    }
                }
            }

            if (fleeTarget)
                foundFlee = MoveNear(fleeTarget);

            if ((!fleeTarget || !foundFlee) && master)
            {
                foundFlee = MoveNear(master);
            }
        }
    }
    else  // bot is not targeted, try to flee dps/healers
    {
        bool isHealer = PlayerbotAI::IsHeal(bot);
        bool needHealer = !isHealer && AI_VALUE2(uint8, "health", "self target") < 50;
        bool isRanged = PlayerbotAI::IsRanged(bot);

        Group* group = bot->GetGroup();
        if (group)
        {
            Unit* fleeTarget = nullptr;
            float fleeDistance = botAI->GetRange("shoot") * 1.5f;
            Unit* spareTarget = nullptr;
            float spareDistance = botAI->GetRange("shoot") * 2.0f;
            std::vector<Unit*> possibleTargets;

            for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
            {
                Player* player = gref->GetSource();
                if (!player || player == bot || !player->IsAlive())
                    continue;

                if ((isHealer && PlayerbotAI::IsHeal(player)) || needHealer)
                {
                    float distanceToHealer = ServerFacade::instance().GetDistance2d(bot, player);
                    float distanceToTarget = ServerFacade::instance().GetDistance2d(player, target);
                    if (distanceToHealer < fleeDistance &&
                        distanceToTarget > (botAI->GetRange("shoot") / 2 + sPlayerbotAIConfig.FollowDistance) &&
                        (needHealer || player->IsWithinLOSInMap(target)))
                    {
                        fleeTarget = player;
                        fleeDistance = distanceToHealer;
                        possibleTargets.push_back(fleeTarget);
                    }
                }
                else if (isRanged && PlayerbotAI::IsRanged(player))
                {
                    float distanceToRanged = ServerFacade::instance().GetDistance2d(bot, player);
                    float distanceToTarget = ServerFacade::instance().GetDistance2d(player, target);
                    if (distanceToRanged < fleeDistance &&
                        distanceToTarget > (botAI->GetRange("shoot") / 2 + sPlayerbotAIConfig.FollowDistance) &&
                        player->IsWithinLOSInMap(target))
                    {
                        fleeTarget = player;
                        fleeDistance = distanceToRanged;
                        possibleTargets.push_back(fleeTarget);
                    }
                }
                // remember any group member in case no one else found
                float distanceToFlee = ServerFacade::instance().GetDistance2d(bot, player);
                float distanceToTarget = ServerFacade::instance().GetDistance2d(player, target);
                if (distanceToFlee < spareDistance &&
                    distanceToTarget > (botAI->GetRange("shoot") / 2 + sPlayerbotAIConfig.FollowDistance) &&
                    player->IsWithinLOSInMap(target))
                {
                    spareTarget = player;
                    spareDistance = distanceToFlee;
                    possibleTargets.push_back(fleeTarget);
                }
            }

            if (!possibleTargets.empty())
                fleeTarget = possibleTargets[urand(0, possibleTargets.size() - 1)];

            if (!fleeTarget)
                fleeTarget = spareTarget;

            if (fleeTarget)
                foundFlee = MoveNear(fleeTarget);

            if ((!fleeTarget || !foundFlee) && master && master->IsAlive() && master->IsWithinLOSInMap(target))
            {
                float distanceToTarget = ServerFacade::instance().GetDistance2d(master, target);
                if (distanceToTarget > (botAI->GetRange("shoot") / 2 + sPlayerbotAIConfig.FollowDistance))
                    foundFlee = MoveNear(master);
            }
        }
    }

    if ((foundFlee || lastFlee) && bot->GetGroup())
    {
        if (!lastFlee)
            AI_VALUE(LastMovement&, "last movement").lastFlee = now;
        else
            AI_VALUE(LastMovement&, "last movement").lastFlee = 0;
    }

    FleeManager manager(bot, botAI->GetRange("flee"), bot->GetAngle(target) + M_PI);
    if (!manager.isUseful())
        return false;

    float rx, ry, rz;
    if (!manager.CalculateDestination(&rx, &ry, &rz))
    {
        botAI->TellError("Nowhere to flee");
        return false;
    }

    bool result = MoveTo(target->GetMapId(), rx, ry, rz);

    if (result)
        AI_VALUE(LastMovement&, "last movement").lastFlee = time(nullptr);

    return result;
}

void MovementAction::ClearIdleState()
{
    context->GetValue<time_t>("stay time")->Set(0);
    context->GetValue<PositionMap&>("position")->Get()["random"].Reset();
}

// Moves away from the target. It starts at the angle directly away from the target, and then
// tries angles in PI/8 steps on the two sides until it finds a valid move.
bool MovementAction::MoveAway(Unit* target, float distance, bool backwards, RetreatPolicy policy)
{
    if (!target)
        return false;

    EmitDebugMove("MoveAway", "mmap", target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());
    float init_angle = target->GetAngle(bot);
    bool rejectDrops = false;
    if (policy == RetreatPolicy::RejectDrops && bot->GetMap()->IsDungeon() && !bot->GetVehicle() &&
        !bot->GetTransport())
    {
        // Refresh stale swim and water-walk flags before the ground check.
        UpdateMovementState();
        rejectDrops = !bot->IsFlying() && !bot->isSwimming() && !bot->Unit::IsFalling() &&
                      !bot->HasUnitMovementFlag(MOVEMENTFLAG_HOVER | MOVEMENTFLAG_WATERWALKING) &&
                      !(bot->GetLiquidData().Status & MAP_LIQUID_STATUS_IN_CONTACT);
    }

    auto tryDirection = [&](float angle)
    {
        float x, y, z;
        bot->GetPosition(x, y, z);
        float const requestedX = x + cos(angle) * distance;
        float const requestedY = y + sin(angle) * distance;
        float dx = requestedX;
        float dy = requestedY;
        float dz = z;
        bool const exact = bot->GetMap()->CheckCollisionAndGetValidCoords(bot, x, y, z, dx, dy, dz);

        // A failed check can send the original point over a ledge. Even a valid point can be on the floor below.
        if (rejectDrops && (!exact || z - dz > MAX_FLEE_DROP_RATIO * bot->GetExactDist2d(dx, dy)))
            return false;

        float const destX = exact ? dx : requestedX;
        float const destY = exact ? dy : requestedY;
        float const destZ = exact ? dz : z;

        // MoveTo refuses a repeat of the current destination, which would turn the bot to the next angle.
        if (bot->isMoving() && IsDuplicateMove(destX, destY, destZ))
            return true;

        return MoveTo(target->GetMapId(), destX, destY, destZ, false, false, true, exact,
                      MovementPriority::MOVEMENT_COMBAT, false, backwards);
    };

    for (float delta = 0; delta <= M_PI / 2; delta += M_PI / 8)
    {
        if (tryDirection(init_angle + delta) || (delta != 0 && tryDirection(init_angle - delta)))
            return true;
    }
    return false;
}

// just calculates average position of group and runs away from that position
bool MovementAction::MoveFromGroup(float distance)
{
    if (Group* group = bot->GetGroup())
    {
        uint32 mapId = bot->GetMapId();
        float closestDist = FLT_MAX;
        float x = 0.0f;
        float y = 0.0f;
        uint32 count = 0;

        for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
        {
            Player* player = gref->GetSource();
            if (!player || player == bot || !player->IsAlive() || player->GetMapId() != mapId)
                continue;
            float dist = bot->GetDistance2d(player);
            if (closestDist > dist)
                closestDist = dist;
            x += player->GetPositionX();
            y += player->GetPositionY();
            count++;
        }

        if (count && closestDist < distance)
        {
            x /= count;
            y /= count;
            // x and y are now average position of the group members
            float angle = bot->GetAngle(x, y) + M_PI;
            EmitDebugMove("MoveFromGroup", "mmap", x, y, bot->GetPositionZ());
            return Move(angle, distance - closestDist);
        }
    }
    return false;
}

bool MovementAction::Move(float angle, float distance)
{
    float x = bot->GetPositionX() + cos(angle) * distance;
    float y = bot->GetPositionY() + sin(angle) * distance;

    // TODO do we need GetMapWaterOrGroundLevel() if we're using CheckCollisionAndGetValidCoords() ?
    float z = bot->GetMapWaterOrGroundLevel(x, y, bot->GetPositionZ());
    if (z == -100000.0f || z == -200000.0f)
        z = bot->GetPositionZ();
    if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                        bot->GetPositionZ(), x, y, z, false))
        return false;

    return MoveTo(bot->GetMapId(), x, y, z);
}

bool MovementAction::GetRandomPointInCone(Position const& origin, float orientation, float halfArc, float minDistance,
                                          float maxDistance, Position& out, float maxBelow, float maxAbove,
                                          uint8 attempts)
{
    constexpr float maxEndOffset = 2.0f;
    constexpr float eyeHeight = 2.0f;

    float const originX = origin.GetPositionX();
    float const originY = origin.GetPositionY();
    float const originZ = origin.GetPositionZ();
    float originGroundZ = originZ;
    bot->UpdateGroundPositionZ(originX, originY, originGroundZ);

    for (uint8 i = 0; i < attempts; ++i)
    {
        float const angle = Position::NormalizeOrientation(orientation + frand(-halfArc, halfArc));
        float const distance = frand(minDistance, maxDistance);
        float const x = originX + distance * std::cos(angle);
        float const y = originY + distance * std::sin(angle);
        float z = originZ;
        bot->UpdateGroundPositionZ(x, y, z);

        float const dz = z - originGroundZ;
        if (dz < -maxBelow || dz > maxAbove)
            continue;

        if (!bot->GetMap()->isInLineOfSight(originX, originY, originZ + eyeHeight, x, y, z + eyeHeight,
                                            bot->GetPhaseMask(), LINEOFSIGHT_ALL_CHECKS,
                                            VMAP::ModelIgnoreFlags::Nothing))
            continue;

        PathGenerator path(bot);
        path.CalculatePath(originX, originY, originZ, x, y, z, false);
        PathType const type = path.GetPathType();
        if (!(type & PATHFIND_NORMAL) ||
            (type & (PATHFIND_NOT_USING_PATH | PATHFIND_NOPATH | PATHFIND_SHORT | PATHFIND_INCOMPLETE)))
            continue;

        G3D::Vector3 const& end = path.GetActualEndPosition();
        if (std::hypot(end.x - x, end.y - y, end.z - z) > maxEndOffset)
            continue;

        out.Relocate(x, y, z);
        return true;
    }

    return false;
}

bool MovementAction::MoveInside(uint32 mapId, float x, float y, float z, float distance, MovementPriority priority)
{
    if (bot->GetDistance2d(x, y) <= distance)
    {
        return false;
    }
    return MoveNear(mapId, x, y, z, distance, priority);
}

// Runs PathGenerator to (x,y,z) with the bot navigation filter. The point is reachable
// when acceptMask contains all bits of the result type.
PathResult MovementAction::GeneratePath(float x, float y, float z, uint32 acceptMask, bool forceDestination)
{
    PathResult result;
    PathGenerator gen(bot);
    gen.CalculatePath(x, y, z, forceDestination);
    PathType const pathType = gen.GetPathType();
    result.reachable = !(pathType & (~acceptMask));
    result.points = gen.GetPath();
    return result;
}

// Logs each new follow spline once. PathType 0x10 or 0x08 in the label shows a straight 2-point line.
void MovementAction::LogMoveSpline(char const* kind, Unit* target)
{
    if (!sPlayerbotAIConfig.HasLog("bot_movement.csv") || !bot->movespline || bot->movespline->Finalized())
        return;

    uint32 const splineId = bot->movespline->GetId();
    if (splineId == lastLoggedMoveSpline)
        return;

    lastLoggedMoveSpline = splineId;

    // first()..last() skips the padding points that some spline modes add around the path.
    auto const& spline = bot->movespline->_Spline();
    if (spline.empty())
        return;

    float length = 0.0f;
    float maxSegment = 0.0f;
    float maxSlope = 0.0f;
    for (int32 i = spline.first() + 1; i <= spline.last(); ++i)
    {
        G3D::Vector3 const& from = spline.getPoint(i - 1);
        G3D::Vector3 const& to = spline.getPoint(i);
        float const flat = std::hypot(to.x - from.x, to.y - from.y);
        float const rise = std::fabs(to.z - from.z);
        length += std::hypot(flat, rise);
        maxSegment = std::max(maxSegment, flat);
        if (flat > 1.0f)
            maxSlope = std::max(maxSlope, std::atan2(rise, flat) * 180.0f / static_cast<float>(M_PI));
    }

    uint32 const pointCount = spline.last() - spline.first() + 1;
    G3D::Vector3 const& dest = spline.getPoint(spline.last());
    PathGenerator path(bot);
    path.CalculatePath(dest.x, dest.y, dest.z);

    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << sPlayerbotAIConfig.GetTimestampStr() << "," << bot->GetName() << ","
        << bot->GetMapId() << "," << bot->GetPositionX() << "," << bot->GetPositionY() << "," << bot->GetPositionZ()
        << "," << dest.x << "," << dest.y << "," << dest.z << "," << length << ",0,0," << pointCount
        << "," << kind << ",type=0x" << std::hex << static_cast<uint32>(path.GetPathType()) << std::dec
        << " maxseg=" << maxSegment << " maxslope=" << maxSlope
        << " target=" << (target ? target->GetName() : "none");
    sPlayerbotAIConfig.Log("bot_movement.csv", out.str().c_str());
}

// Without a mesh path, a point move goes in a straight line through the terrain. Callers skip the move.
bool MovementAction::HasGroundPath(char const* kind, float x, float y, float z)
{
    PathGenerator path(bot);
    path.CalculatePath(x, y, z);
    PathType const type = path.GetPathType();
    if (!(type & PATHFIND_NOPATH))
        return true;

    if (sPlayerbotAIConfig.HasLog("bot_movement.csv"))
    {
        std::ostringstream out;
        out << std::fixed << std::setprecision(1) << sPlayerbotAIConfig.GetTimestampStr() << "," << bot->GetName()
            << "," << bot->GetMapId() << "," << bot->GetPositionX() << "," << bot->GetPositionY() << ","
            << bot->GetPositionZ() << "," << x << "," << y << "," << z << "," << bot->GetExactDist(x, y, z)
            << ",0,0,0," << kind << "-nopath,type=0x" << std::hex << static_cast<uint32>(type);
        sPlayerbotAIConfig.Log("bot_movement.csv", out.str().c_str());
    }
    return false;
}

// Dispatches one engine MovePoint (or the backwards variant) for the mover.
void MovementAction::DoMovePoint(Unit* unit, float x, float y, float z, bool generatePath, bool backwards)
{
    if (!unit)
        return;

    MotionMaster* mm = unit->GetMotionMaster();
    if (!mm)
        return;

    // bot water collision correction
    if (unit->HasUnitMovementFlag(MOVEMENTFLAG_WATERWALKING) && unit->HasWaterWalkAura())
    {
        float gZ = unit->GetMapWaterOrGroundLevel(unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ());
        unit->UpdatePosition(unit->GetPositionX(), unit->GetPositionY(), gZ, false);
    }

    mm->Clear();
    if (backwards)
    {
        mm->MovePointBackwards(
            /*id*/ 0,
            /*coords*/ x, y, z,
            /*generatePath*/ generatePath,
            /*forceDestination*/ false);
        return;
    }
    else
    {
        mm->MovePoint(
            /*id*/ 0,
            /*coords*/ x, y, z,
            /*forcedMovement*/ FORCED_MOVEMENT_NONE,
            /*speed*/ 0.f,
            /*orientation*/ 0.f,
            /*generatePath*/ generatePath,  // true => terrain path (2d mmap); false => straight spline (3d vmap)
            /*forceDestination*/ false);
    }
}

bool FleeAction::Execute(Event /*event*/)
{
    return MoveAway(AI_VALUE(Unit*, "current target"), sPlayerbotAIConfig.FleeDistance, true,
                    RetreatPolicy::RejectDrops);
}

bool FleeAction::isUseful()
{
    if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) != nullptr)
        return false;

    Unit* target = AI_VALUE(Unit*, "current target");
    if (target && target->IsInWorld() && !bot->IsWithinMeleeRange(target))
        return false;

    return true;
}

bool FleeWithPetAction::Execute(Event /*event*/)
{
    if (bot->GetPet())
        botAI->PetFollow();

    return Flee(AI_VALUE(Unit*, "current target"));
}

bool AvoidAoeAction::isUseful()
{
    if (HasLastMove && std::chrono::steady_clock::now() - LastMoveTime < std::chrono::milliseconds(MoveInterval))
        return false;

    GuidVector traps = AI_VALUE(GuidVector, "nearest trap with damage");
    GuidVector triggers = AI_VALUE(GuidVector, "possible triggers");
    return AI_VALUE(Aura*, "area debuff") || !traps.empty() || !triggers.empty();
}

bool AvoidAoeAction::Execute(Event /*event*/)
{
    // Case #1: Aura with dynamic object (e.g. rain of fire)
    // Case #2: Trap game object with spell (e.g. lava bomb)
    // Case #3: Trigger npc (e.g. Lesser shadow fissure)
    if (!AvoidAuraWithDynamicObj() && !AvoidGameObjectWithDamage() && !AvoidUnitWithDamageAura())
        return false;

    // The core holds a point move while a channel prevents movement. A case returns false when its move
    // fails, so a failed move does not stop a channel.
    if (bot->IsMovementPreventedByCasting())
        bot->InterruptSpell(CURRENT_CHANNELED_SPELL);

    return true;
}

namespace
{
constexpr float AREA_EXIT_MARGIN = 1.5f;
constexpr uint32 FLEE_INFO_RETENTION_MS = 5000;
constexpr size_t FLEE_INFO_MAX_SIZE = 10;
// Measured from the centre's angle to the bot, so each spot is a longer walk than the one before.
constexpr float AREA_EXIT_ANGLES[] = {0.0f,           float(M_PI) / 4,     -float(M_PI) / 4,     float(M_PI) / 2,
                                      -float(M_PI) / 2, float(M_PI) * 3 / 4, -float(M_PI) * 3 / 4, float(M_PI)};

void PruneFleeInfo(std::list<FleeInfo>& infoList)
{
    uint32 const curTS = getMSTime();
    while (!infoList.empty() &&
           (infoList.size() > FLEE_INFO_MAX_SIZE || curTS - infoList.front().timestamp > FLEE_INFO_RETENTION_MS))
        infoList.pop_front();
}
}  // namespace

bool AvoidAoeAction::AvoidAuraWithDynamicObj()
{
    Aura* aura = AI_VALUE(Aura*, "area debuff");
    if (!aura || aura->IsRemoved() || aura->IsExpired())
        return false;

    if (!aura->GetOwner() || !aura->GetOwner()->IsInWorld())
        return false;

    // The aura owner can change between two checks. An aura that is not a dynobj aura
    // crashes GetDynobjOwner below.
    if (aura->GetType() != DYNOBJ_AURA_TYPE)
        return false;

    SpellInfo const* spellInfo = aura->GetSpellInfo();
    if (!spellInfo)
        return false;

    if (sPlayerbotAIConfig.AoeAvoidSpellWhitelist.find(spellInfo->Id) !=
        sPlayerbotAIConfig.AoeAvoidSpellWhitelist.end())
        return false;

    DynamicObject* dynOwner = aura->GetDynobjOwner();
    if (!dynOwner || !dynOwner->IsInWorld())
        return false;

    float radius = dynOwner->GetRadius();
    if (!radius || radius > sPlayerbotAIConfig.MaxAoeAvoidRadius)
        return false;
    if (bot->GetDistance(dynOwner) > radius)
        return false;

    std::ostringstream name;
    name << spellInfo->SpellName[LOCALE_enUS];
    // Both moves below are refused while the last combat move still runs; skip their searches.
    if (!IsMovingAllowed() || IsWaitingForLastMove(MovementPriority::MOVEMENT_COMBAT))
        return false;
    // The same reach test as the in-cloud check above (GetDistance less both object sizes).
    float const edge = radius + bot->GetObjectSize() + dynOwner->GetObjectSize();
    std::vector<Position> const clouds = EncounterHelpers::GetDynamicObjectPositions(
        bot, bot->GetExactDist(dynOwner) + 2 * edge + AREA_EXIT_MARGIN, dynOwner->GetSpellId());
    if (StepOutOfArea(dynOwner->GetPosition(), edge, clouds) || FleePosition(dynOwner->GetPosition(), radius))
    {
        if (sPlayerbotAIConfig.TellWhenAvoidAoe && lastTellTimer < time(NULL) - 10)
        {
            lastTellTimer = time(NULL);
            LastMoveTime = std::chrono::steady_clock::now();
            HasLastMove = true;
            std::ostringstream out;
            out << "I'm avoiding " << name.str() << " (" << spellInfo->Id << ")" << " Radius " << radius << " - [Aura]";
            bot->Say(out.str(), LANG_UNIVERSAL);
        }
        return true;
    }
    return false;
}

bool AvoidAoeAction::AvoidGameObjectWithDamage()
{
    GuidVector traps = AI_VALUE(GuidVector, "nearest trap with damage");
    if (traps.empty())
    {
        return false;
    }
    for (ObjectGuid& guid : traps)
    {
        GameObject* go = botAI->GetGameObject(guid);
        if (!go || !go->IsInWorld())
        {
            continue;
        }
        if (go->GetGoType() != GAMEOBJECT_TYPE_TRAP)
        {
            continue;
        }
        GameObjectTemplate const* goInfo = go->GetGOInfo();
        if (!goInfo)
        {
            continue;
        }
        // 0 trap with no despawn after cast. 1 trap despawns after cast. 2 bomb casts on spawn.
        if (goInfo->trap.type != 0)
            continue;

        uint32 spellId = goInfo->trap.spellId;
        if (!spellId)
        {
            continue;
        }

        if (sPlayerbotAIConfig.AoeAvoidSpellWhitelist.find(spellId) !=
            sPlayerbotAIConfig.AoeAvoidSpellWhitelist.end())
            continue;

        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
        if (!spellInfo || spellInfo->IsPositive())
        {
            continue;
        }

        float radius = (float)goInfo->trap.diameter / 2 + go->GetCombatReach();
        if (!radius || radius > sPlayerbotAIConfig.MaxAoeAvoidRadius)
            continue;

        if (bot->GetDistance(go) > radius)
        {
            continue;
        }
        std::ostringstream name;
        name << spellInfo->SpellName[LOCALE_enUS];
        if (FleePosition(go->GetPosition(), radius))
        {
            if (sPlayerbotAIConfig.TellWhenAvoidAoe && lastTellTimer < time(NULL) - 10)
            {
                lastTellTimer = time(NULL);
                LastMoveTime = std::chrono::steady_clock::now();
                HasLastMove = true;
                std::ostringstream out;
                out << "I'm avoiding " << name.str() << " (" << spellInfo->Id << ")" << " Radius " << radius
                    << " - [Trap]";
                bot->Say(out.str(), LANG_UNIVERSAL);
            }
            return true;
        }
    }
    return false;
}

bool AvoidAoeAction::AvoidUnitWithDamageAura()
{
    GuidVector triggers = AI_VALUE(GuidVector, "possible triggers");
    if (triggers.empty())
    {
        return false;
    }
    for (ObjectGuid& guid : triggers)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (!unit || !unit->IsInWorld())
        {
            continue;
        }
        if (!unit->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
        {
            return false;
        }
        Unit::AuraEffectList const& aurasPeriodicTriggerSpell =
            unit->GetAuraEffectsByType(SPELL_AURA_PERIODIC_TRIGGER_SPELL);
        Unit::AuraEffectList const& aurasPeriodicTriggerWithValueSpell =
            unit->GetAuraEffectsByType(SPELL_AURA_PERIODIC_TRIGGER_SPELL_WITH_VALUE);
        for (Unit::AuraEffectList const& list : {aurasPeriodicTriggerSpell, aurasPeriodicTriggerWithValueSpell})
        {
            for (auto i = list.begin(); i != list.end(); ++i)
            {
                AuraEffect* aurEff = *i;
                SpellInfo const* spellInfo = aurEff->GetSpellInfo();
                if (!spellInfo)
                    continue;
                SpellInfo const* triggerSpellInfo =
                    sSpellMgr->GetSpellInfo(spellInfo->Effects[aurEff->GetEffIndex()].TriggerSpell);
                if (!triggerSpellInfo)
                    continue;
                if (sPlayerbotAIConfig.AoeAvoidSpellWhitelist.find(triggerSpellInfo->Id) !=
                    sPlayerbotAIConfig.AoeAvoidSpellWhitelist.end())
                    return false;
                for (int j = 0; j < MAX_SPELL_EFFECTS; j++)
                {
                    if (triggerSpellInfo->Effects[j].Effect == SPELL_EFFECT_SCHOOL_DAMAGE)
                    {
                        float radius = triggerSpellInfo->Effects[j].CalcRadius();
                        if (bot->GetDistance(unit) > radius)
                        {
                            break;
                        }
                        if (!radius || radius > sPlayerbotAIConfig.MaxAoeAvoidRadius)
                            continue;
                        std::ostringstream name;
                        name << triggerSpellInfo->SpellName[LOCALE_enUS];
                        if (FleePosition(unit->GetPosition(), radius))
                        {
                            if (sPlayerbotAIConfig.TellWhenAvoidAoe && lastTellTimer < time(NULL) - 10)
                            {
                                lastTellTimer = time(NULL);
                                LastMoveTime = std::chrono::steady_clock::now();
                                HasLastMove = true;
                                std::ostringstream out;
                                out << "I'm avoiding " << name.str() << " (" << triggerSpellInfo->Id << ")"
                                    << " Radius " << radius << " - [Unit Trigger]";
                                bot->Say(out.str(), LANG_UNIVERSAL);
                            }
                            return true;
                        }
                    }
                }
            }
        }
    }
    return false;
}

// Selects the best near spot for a melee bot to step out of the danger zone at pos. It prefers
// spots on the left or right of the current target, so that the bot can continue to attack.
Position MovementAction::BestPositionForMeleeToFlee(Position pos, float radius)
{
    Unit* currentTarget = AI_VALUE(Unit*, "current target");
    std::vector<CheckAngle> possibleAngles;
    if (currentTarget)
    {
        // Normally, move to left or right is the best position
        bool isTanking = (!currentTarget->isFrozen()
            && !currentTarget->HasRootAura()) && (currentTarget->GetVictim() == bot);
        float angle = bot->GetAngle(currentTarget);
        float angleLeft = angle + (float)M_PI / 2;
        float angleRight = angle - (float)M_PI / 2;
        possibleAngles.push_back({angleLeft, false});
        possibleAngles.push_back({angleRight, false});
        possibleAngles.push_back({angle, true});
        if (isTanking)
        {
            possibleAngles.push_back({angle + (float)M_PI, false});
            possibleAngles.push_back({bot->GetAngle(&pos) - (float)M_PI, false});
        }
    }
    else
    {
        float angleTo = bot->GetAngle(&pos) - (float)M_PI;
        possibleAngles.push_back({angleTo, false});
    }
    float farestDis = 0.0f;
    Position bestPos;
    for (CheckAngle& checkAngle : possibleAngles)
    {
        float angle = checkAngle.angle;
        std::list<FleeInfo>& infoList = AI_VALUE(std::list<FleeInfo>&, "recently flee info");
        if (!CheckLastFlee(angle, infoList))
        {
            continue;
        }
        bool strict = checkAngle.strict;
        float fleeDis = std::min(radius + 1.0f, sPlayerbotAIConfig.FleeDistance);
        float dx = bot->GetPositionX() + cos(angle) * fleeDis;
        float dy = bot->GetPositionY() + sin(angle) * fleeDis;
        float dz = bot->GetPositionZ();
        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), dx, dy, dz))
        {
            continue;
        }
        Position fleePos{dx, dy, dz};
        if (strict && currentTarget &&
            fleePos.GetExactDist(currentTarget) - currentTarget->GetCombatReach() >
                sPlayerbotAIConfig.TooCloseDistance &&
            bot->IsWithinMeleeRange(currentTarget))
        {
            continue;
        }
        if (pos.GetExactDist(fleePos) > farestDis)
        {
            farestDis = pos.GetExactDist(fleePos);
            bestPos = fleePos;
        }
    }
    if (farestDis > 0.0f)
    {
        return bestPos;
    }
    return Position();
}

// The ranged version of the function above. It also permits a move directly away, but keeps
// the result in the cast range of the current target.
Position MovementAction::BestPositionForRangedToFlee(Position pos, float radius)
{
    Unit* currentTarget = AI_VALUE(Unit*, "current target");
    std::vector<CheckAngle> possibleAngles;
    float angleToTarget = 0.0f;
    float angleFleeFromCenter = bot->GetAngle(&pos) - (float)M_PI;
    if (currentTarget)
    {
        // Normally, move to left or right is the best position
        angleToTarget = bot->GetAngle(currentTarget);
        float angleLeft = angleToTarget + (float)M_PI / 2;
        float angleRight = angleToTarget - (float)M_PI / 2;
        possibleAngles.push_back({angleLeft, false});
        possibleAngles.push_back({angleRight, false});
        possibleAngles.push_back({angleToTarget + (float)M_PI, true});
        possibleAngles.push_back({angleToTarget, true});
        possibleAngles.push_back({angleFleeFromCenter, true});
    }
    else
    {
        possibleAngles.push_back({angleFleeFromCenter, false});
    }
    float farestDis = 0.0f;
    Position bestPos;
    for (CheckAngle& checkAngle : possibleAngles)
    {
        float angle = checkAngle.angle;
        std::list<FleeInfo>& infoList = AI_VALUE(std::list<FleeInfo>&, "recently flee info");
        if (!CheckLastFlee(angle, infoList))
        {
            continue;
        }
        bool strict = checkAngle.strict;
        float fleeDis = std::min(radius + 1.0f, sPlayerbotAIConfig.FleeDistance);
        float dx = bot->GetPositionX() + cos(angle) * fleeDis;
        float dy = bot->GetPositionY() + sin(angle) * fleeDis;
        float dz = bot->GetPositionZ();
        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), dx, dy, dz))
        {
            continue;
        }
        Position fleePos{dx, dy, dz};
        if (strict && currentTarget &&
            fleePos.GetExactDist(currentTarget) - currentTarget->GetCombatReach() > sPlayerbotAIConfig.SpellDistance)
        {
            continue;
        }
        if (strict && currentTarget &&
            fleePos.GetExactDist(currentTarget) - currentTarget->GetCombatReach() <
                (sPlayerbotAIConfig.TooCloseDistance))
        {
            continue;
        }

        if (pos.GetExactDist(fleePos) > farestDis)
        {
            farestDis = pos.GetExactDist(fleePos);
            bestPos = fleePos;
        }
    }
    if (farestDis > 0.0f)
    {
        return bestPos;
    }
    return Position();
}

// Steps out of a dangerous area at pos, and records the flee. Thus the next flee does not
// go back into the same area.
bool MovementAction::FleePosition(Position pos, float radius, uint32 minInterval)
{
    std::list<FleeInfo>& infoList = AI_VALUE(std::list<FleeInfo>&, "recently flee info");

    if (!infoList.empty() && getMSTime() - infoList.back().timestamp < minInterval)
        return false;

    Position bestPos;
    if (PlayerbotAI::IsMelee(bot))
    {
        bestPos = BestPositionForMeleeToFlee(pos, radius);
    }
    else
    {
        bestPos = BestPositionForRangedToFlee(pos, radius);
    }
    if (bestPos != Position())
    {
        EmitDebugMove("FleePosition", "mmap", bestPos.GetPositionX(), bestPos.GetPositionY(), bestPos.GetPositionZ());
        if (MoveTo(bot->GetMapId(), bestPos.GetPositionX(), bestPos.GetPositionY(), bestPos.GetPositionZ(), false,
                   false, true, false, MovementPriority::MOVEMENT_COMBAT))
        {
            RecordFlee(pos, radius, bot->GetAngle(&bestPos));
            return true;
        }
    }
    return false;
}

bool MovementAction::StepOutOfArea(Position const& centre, float radius, std::vector<Position> const& otherAreas,
                                   uint32 minInterval)
{
    // FleePosition steps at most 5 yd from the bot and never checks the spot against the area, so from
    // near the centre it often ends inside.
    std::list<FleeInfo>& infoList = AI_VALUE(std::list<FleeInfo>&, "recently flee info");
    if (!infoList.empty() && getMSTime() - infoList.back().timestamp < minInterval)
        return false;

    float const exitDistance = radius + AREA_EXIT_MARGIN;
    Unit* target = AI_VALUE(Unit*, "current target");
    bool const melee = PlayerbotAI::IsMelee(bot);
    // A tank backs away from its target, which follows it and keeps facing away from the group. A tank bot
    // counts even while it has lost aggro for a moment (a tank swap, a pet's taunt), so it never steps toward
    // the target; other melee count only while the target attacks them and can follow them.
    bool const tanking = target && melee &&
                         (PlayerbotAI::IsTank(bot) ||
                          (target->GetVictim() == bot && !target->isFrozen() && !target->HasRootAura()));
    // On the centre every spot is the same walk; start away from the target instead of at angle 0.
    float const base =
        target && centre.GetExactDist2d(bot) < 0.5f ? target->GetAngle(bot) : centre.GetAngle(bot);

    auto const fits = [&](Position const& spot)
    {
        if (std::any_of(otherAreas.begin(), otherAreas.end(),
                        [&](Position const& other) { return other.GetExactDist(spot) < radius; }) ||
            !CheckLastFlee(bot->GetAngle(&spot), infoList))
            return false;

        if (target && melee)
        {
            // Melee take only spots on their side of the target: the tank doesn't walk through the boss and
            // turn it on the group, and melee behind it don't step round to its front.
            float turn = Position::NormalizeOrientation(target->GetAngle(&spot) - target->GetAngle(bot));
            if (turn > float(M_PI))
                turn = 2 * float(M_PI) - turn;
            if (turn > float(M_PI) / 2 + 0.01f)
                return false;
            // The tank also steps no closer to its target, which follows it; other melee stay in reach.
            return tanking ? spot.GetExactDist2d(target) >= bot->GetExactDist2d(target)
                           : spot.GetExactDist(target) <= bot->GetMeleeRange(target);
        }
        if (target)
        {
            float const reach = spot.GetExactDist(target) - target->GetCombatReach();
            return reach <= sPlayerbotAIConfig.SpellDistance && reach >= sPlayerbotAIConfig.TooCloseDistance;
        }
        return true;
    };

    for (float offset : AREA_EXIT_ANGLES)
    {
        float x = centre.GetPositionX() + std::cos(base + offset) * exitDistance;
        float y = centre.GetPositionY() + std::sin(base + offset) * exitDistance;
        float z = bot->GetPositionZ();
        Position spot(x, y, z);
        if (!fits(spot) || !bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(),
                                                                           bot->GetPositionY(), bot->GetPositionZ(),
                                                                           x, y, z))
            continue;

        // The collision check follows the path mesh, which can run down a steep side past a cliff edge. A step
        // out of a cloud stays on the same ground: nothing steeper than 45 degrees up or down from the bot.
        if (std::abs(z - bot->GetPositionZ()) > bot->GetExactDist2d(x, y))
            continue;

        // A wall can cut the spot short, so check it again where it ended up.
        spot.Relocate(x, y, z);
        if (spot.GetExactDist(centre) < radius || !fits(spot))
            continue;

        // MoveTo refuses a repeat of the current destination, which would turn the bot to the next spot.
        if ((bot->isMoving() && IsDuplicateMove(x, y, z)) ||
            MoveTo(bot->GetMapId(), x, y, z, false, false, true, false, MovementPriority::MOVEMENT_COMBAT))
        {
            RecordFlee(centre, radius, bot->GetAngle(&spot));
            return true;
        }
    }
    return false;
}

void MovementAction::RecordFlee(Position const& pos, float radius, float angle)
{
    std::list<FleeInfo>& infoList = AI_VALUE(std::list<FleeInfo>&, "recently flee info");
    PruneFleeInfo(infoList);
    infoList.push_back({pos, radius, angle, getMSTime()});
}

// Returns false if curAngle points approximately back into a direction that the bot fled from
// in the last 5 seconds.
bool MovementAction::CheckLastFlee(float curAngle, std::list<FleeInfo>& infoList)
{
    uint32 curTS = getMSTime();
    curAngle = Position::NormalizeOrientation(curAngle);
    PruneFleeInfo(infoList);
    for (FleeInfo& info : infoList)
    {
        // more than 5 sec
        if (curTS - info.timestamp > FLEE_INFO_RETENTION_MS)
        {
            continue;
        }
        float revAngle = Position::NormalizeOrientation(info.angle + M_PI);
        // angle too close
        if (fabs(revAngle - curAngle) < M_PI / 4)
        {
            return false;
        }
    }
    return true;
}

bool CombatFormationMoveAction::isUseful()
{
    if (HasLastMove && std::chrono::steady_clock::now() - LastMoveTime < std::chrono::milliseconds(MoveInterval))
        return false;

    if (bot->GetCurrentSpell(CURRENT_CHANNELED_SPELL) != nullptr)
        return false;

    return true;
}

bool CombatFormationMoveAction::Execute(Event /*event*/)
{
    float dis = AI_VALUE(float, "disperse distance");
    if (dis <= 0.0f || (!bot->IsInCombat() && botAI->HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT)) ||
        (bot->IsInCombat() && botAI->HasStrategy("stay", BotState::BOT_STATE_COMBAT)))
        return false;
    Player* playerToLeave = NearestGroupMember(dis);
    if (playerToLeave && bot->GetExactDist(playerToLeave) < dis)
    {
        if (FleePosition(playerToLeave->GetPosition(), dis))
        {
            LastMoveTime = std::chrono::steady_clock::now();
            HasLastMove = true;
        }
    }
    return false;
}

Position CombatFormationMoveAction::AverageGroupPos(float dis, bool ranged, bool self)
{
    float averageX = 0, averageY = 0, averageZ = 0;
    int cnt = 0;
    Group* group = bot->GetGroup();
    if (!group)
    {
        return Position();
    }
    Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
    for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
    {
        Player* member = ObjectAccessor::FindPlayer(itr->guid);
        if (!member)
            continue;

        if (!self && member == bot)
            continue;

        if (ranged && !PlayerbotAI::IsRanged(member))
            continue;

        if (!member->IsAlive() || member->GetMapId() != bot->GetMapId() || member->IsCharmed() ||
            ServerFacade::instance().GetDistance2d(bot, member) > dis)
            continue;

        averageX += member->GetPositionX();
        averageY += member->GetPositionY();
        averageZ += member->GetPositionZ();
    }
    averageX /= cnt;
    averageY /= cnt;
    averageZ /= cnt;
    return Position(averageX, averageY, averageZ);
}

float CombatFormationMoveAction::AverageGroupAngle(Unit* from, bool ranged, bool self)
{
    Group* group = bot->GetGroup();
    if (!from || !group)
    {
        return 0.0f;
    }
    float sumX = 0.0f;
    float sumY = 0.0f;
    int cnt = 0;
    Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
    for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
    {
        Player* member = ObjectAccessor::FindPlayer(itr->guid);
        if (!member)
            continue;

        if (!self && member == bot)
            continue;

        if (ranged && !PlayerbotAI::IsRanged(member))
            continue;

        if (!member->IsAlive() || member->GetMapId() != bot->GetMapId() || member->IsCharmed() ||
            ServerFacade::instance().GetDistance2d(bot, member) > sPlayerbotAIConfig.SightDistance)
            continue;

        cnt++;
        sumX += member->GetPositionX() - from->GetPositionX();
        sumY += member->GetPositionY() - from->GetPositionY();
    }
    if (cnt == 0)
        return 0.0f;

    return atan2(sumY, sumX);
}

Position CombatFormationMoveAction::GetNearestPosition(std::vector<Position> const& positions)
{
    Position result;
    for (Position const& pos : positions)
    {
        if (bot->GetExactDist(pos) < bot->GetExactDist(result))
            result = pos;
    }
    return result;
}

// The distance for GetNearPoint, which adds the target's combat reach.
float CombatFormationMoveAction::GetTurnDistance(Unit* target)
{
    float const meleeRange = bot->GetMeleeRange(target);
    float distance = bot->GetExactDist2d(target);

    // The straight walk round the target cuts closer to it. Keep the distance of the point where the walk ends.
    if (bot->isMoving())
    {
        float const endDistance = target->GetExactDist2d(AI_VALUE(LastMovement&, "last movement").lastMoveShort);
        if (endDistance <= meleeRange)
            distance = std::max(distance, endDistance);
    }

    // At less than half the melee range, the target moves backward.
    return std::max(distance, meleeRange / 2) - target->GetCombatReach();
}

// Walks to the nearer of the two angles round the target. The bot keeps its distance to the target.
bool CombatFormationMoveAction::MoveRoundTarget(Unit* target, float angle1, float angle2)
{
    float const dist = GetTurnDistance(target);
    std::vector<Position> availablePos;
    for (float const goodAngle : {angle1, angle2})
    {
        float x, y, z;
        target->GetNearPoint(bot, x, y, z, 0.0f, dist, goodAngle);
        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), x, y, z))
            continue;

        /// @todo: movement control now is a mess, prepare to rewrite
        std::list<FleeInfo>& infoList = AI_VALUE(std::list<FleeInfo>&, "recently flee info");
        Position const pos(x, y, z);
        if (CheckLastFlee(bot->GetAngle(&pos), infoList))
            availablePos.push_back(pos);
    }

    if (availablePos.empty())
        return false;

    Position const nearest = GetNearestPosition(availablePos);
    // A duplicate means that the walk to this point goes on. Do not let "reach melee" replace it.
    return MoveTo(bot->GetMapId(), nearest.GetPositionX(), nearest.GetPositionY(), nearest.GetPositionZ(), false, false,
                  false, true, MovementPriority::MOVEMENT_COMBAT) ||
           (bot->isMoving() &&
            IsDuplicateMove(nearest.GetPositionX(), nearest.GetPositionY(), nearest.GetPositionZ()));
}

Player* CombatFormationMoveAction::NearestGroupMember(float dis)
{
    float nearestDis = 10000.0f;
    Player* result = nullptr;
    Group* group = bot->GetGroup();
    if (!group)
    {
        return result;
    }
    Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
    for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
    {
        Player* member = ObjectAccessor::FindPlayer(itr->guid);
        if (!member || !member->IsAlive() || member == bot || member->GetMapId() != bot->GetMapId() ||
            member->IsCharmed() || ServerFacade::instance().GetDistance2d(bot, member) > dis)
            continue;
        if (nearestDis > bot->GetExactDist(member))
        {
            result = member;
            nearestDis = bot->GetExactDist(member);
        }
    }
    return result;
}

bool TankFaceAction::Execute(Event /*event*/)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    if (!bot->GetGroup())
        return false;

    if (!bot->IsWithinMeleeRange(target) || target->isMoving())
        return false;

    if (!AI_VALUE2(bool, "has aggro", "current target"))
        return false;

    float averageAngle = AverageGroupAngle(target, true);

    if (averageAngle == 0.0f)
        return false;

    float deltaAngle = Position::NormalizeOrientation(averageAngle - target->GetAngle(bot));
    if (deltaAngle > M_PI)
        deltaAngle -= 2.0f * M_PI;  // -PI..PI

    float tolerable = M_PI_2;

    if (fabs(deltaAngle) > tolerable)
        return false;

    float goodAngle1 = Position::NormalizeOrientation(averageAngle + M_PI * 3 / 5);
    float goodAngle2 = Position::NormalizeOrientation(averageAngle - M_PI * 3 / 5);

    return MoveRoundTarget(target, goodAngle1, goodAngle2);
}

bool RearFlankAction::isUseful()
{
    Unit const* target = GetTarget();
    if (!target)
        return false;

    // Need to double the front angle check to account for mirrored angle.
    bool inFront = target->HasInArc(2.f * minAngle, bot);
    // Rear check does not need to double this angle as the logic is inverted
    // and we are subtracting from 2pi.
    bool inRear = !target->HasInArc((2.f * M_PI) - maxAngle, bot);

    return inFront || inRear;
}

bool RearFlankAction::Execute(Event /*event*/)
{
    Unit const* target = GetTarget();
    if (!target)
        return false;

    float angle = frand(minAngle, maxAngle);
    float baseDistance = bot->GetMeleeRange(target) * 0.5f;
    Position leftFlank = target->GetPosition();
    Position rightFlank = target->GetPosition();
    Position* destination = nullptr;
    leftFlank.RelocatePolarOffset(angle, baseDistance + distance);
    rightFlank.RelocatePolarOffset(-angle, baseDistance + distance);

    if (bot->GetExactDist2d(leftFlank) < bot->GetExactDist2d(rightFlank))
    {
        destination = &leftFlank;
    }
    else
    {
        destination = &rightFlank;
    }

    return MoveTo(bot->GetMapId(), destination->GetPositionX(), destination->GetPositionY(),
                  destination->GetPositionZ(), false, false, false, true, MovementPriority::MOVEMENT_COMBAT);
}

Unit* BossRearFlankAction::GetTarget()
{
    return AI_VALUE2(Unit*, "find target", bossName);
}

bool DisperseSetAction::Execute(Event event)
{
    std::string const text = event.getParam();
    if (text == "disable")
    {
        RESET_AI_VALUE(float, "disperse distance");
        PlayerbotRepository::instance().Save(botAI);
        botAI->TellMasterNoFacing("Disable disperse");
        return true;
    }
    if (text == "enable" || text == "reset")
    {
        if (PlayerbotAI::IsMelee(bot))
        {
            SET_AI_VALUE(float, "disperse distance", DEFAULT_DISPERSE_DISTANCE_MELEE);
        }
        else
        {
            SET_AI_VALUE(float, "disperse distance", DEFAULT_DISPERSE_DISTANCE_RANGED);
        }
        PlayerbotRepository::instance().Save(botAI);
        float dis = AI_VALUE(float, "disperse distance");
        std::ostringstream out;
        out << "Enable disperse distance " << std::setprecision(2) << dis;
        botAI->TellMasterNoFacing(out.str());
        return true;
    }
    if (text == "increase")
    {
        float dis = AI_VALUE(float, "disperse distance");
        std::ostringstream out;
        if (dis <= 0.0f)
        {
            out << "Enable disperse first";
            botAI->TellMasterNoFacing(out.str());
            return true;
        }
        dis += 1.0f;
        SET_AI_VALUE(float, "disperse distance", dis);
        PlayerbotRepository::instance().Save(botAI);
        out << "Increase disperse distance to " << std::setprecision(2) << dis;
        botAI->TellMasterNoFacing(out.str());
        return true;
    }
    if (text == "decrease")
    {
        float dis = AI_VALUE(float, "disperse distance");
        dis -= 1.0f;
        if (dis <= 0.0f)
        {
            dis += 1.0f;
        }
        SET_AI_VALUE(float, "disperse distance", dis);
        PlayerbotRepository::instance().Save(botAI);
        std::ostringstream out;
        out << "Increase disperse distance to " << std::setprecision(2) << dis;
        botAI->TellMasterNoFacing(out.str());
        return true;
    }
    if (text.starts_with("set"))
    {
        float dis = -1.0f;
        ;
        sscanf(text.c_str(), "set %f", &dis);
        std::ostringstream out;
        if (dis < 0 || dis > 100.0f)
        {
            out << "Invalid disperse distance " << std::setprecision(2) << dis;
        }
        else
        {
            SET_AI_VALUE(float, "disperse distance", dis);
            PlayerbotRepository::instance().Save(botAI);
            out << "Set disperse distance to " << std::setprecision(2) << dis;
        }
        botAI->TellMasterNoFacing(out.str());
        return true;
    }
    std::ostringstream out;
    out << "Usage: disperse [enable | disable | increase | decrease | set {distance}]";
    float dis = AI_VALUE(float, "disperse distance");
    if (dis > 0.0f)
    {
        out << "(Current disperse distance: " << std::setprecision(2) << dis << ")";
    }
    botAI->TellMasterNoFacing(out.str());
    return true;
}

bool RunAwayAction::Execute(Event /*event*/) { return Flee(AI_VALUE(Unit*, "group leader")); }

bool MoveToLootAction::Execute(Event /*event*/)
{
    LootObjectStack* availableLoot = AI_VALUE(LootObjectStack*, "available loot");
    if (availableLoot->IsLootPending() || bot->GetLootGUID())
    {
        lootWatchGuid.Clear();
        return false;
    }

    LootObject loot = AI_VALUE(LootObject, "loot target");
    if (!loot.IsLootPossible(bot))
    {
        lootWatchGuid.Clear();
        return false;
    }

    WorldObject* target = loot.GetWorldObject(bot);
    if (!target)
        return false;

    float const distance = bot->GetDistance(target);
    uint32 const nowMs = getMSTime();

    constexpr uint32 evalGapMs = 10000;    // longer than the slowest out-of-combat tick (1-3 s)
    constexpr uint32 noProgressMs = 5000;  // give up on a target after 5s without progress
    constexpr float reachedMargin = 2.0f;  // near-target distance jitter margin

    if (loot.guid != lootWatchGuid || nowMs - lootWatchLastEvalMs > evalGapMs)
    {
        lootWatchGuid = loot.guid;
        lootWatchDistance = distance;
        lootWatchMs = nowMs;
    }
    else if (distance < lootWatchDistance - 0.5f)
    {
        lootWatchDistance = distance;
        lootWatchMs = nowMs;
    }
    lootWatchLastEvalMs = nowMs;

    // Drop a target the bot is not getting closer to (blocked path, pulled elsewhere), so the next
    // pickup chooses a closer reachable one.
    if (distance > sPlayerbotAIConfig.ContactDistance + reachedMargin && nowMs - lootWatchMs >= noProgressMs)
    {
        availableLoot->DeferLoot(loot.guid);
        if (AI_VALUE(LootObject, "loot target").guid == loot.guid)
            context->GetValue<LootObject>("loot target")->Set(LootObject());
        lootWatchGuid.Clear();
        return false;
    }

    return MoveNear(target, sPlayerbotAIConfig.ContactDistance);
}

bool MoveOutOfEnemyContactAction::Execute(Event /*event*/)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    return MoveTo(target, sPlayerbotAIConfig.ContactDistance);
}

bool MoveOutOfEnemyContactAction::isUseful() { return AI_VALUE2(bool, "inside target", "current target"); }

bool SetFacingTargetAction::Execute(Event /*event*/)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    if (bot->HasUnitState(UNIT_STATE_IN_FLIGHT))
        return true;

    ServerFacade::instance().SetFacingTo(bot, target);
    botAI->SetNextCheckDelay(sPlayerbotAIConfig.ReactDelay);
    return true;
}

bool SetFacingTargetAction::isUseful() { return !AI_VALUE2(bool, "facing", "current target"); }

bool SetFacingTargetAction::isPossible()
{
    if (bot->isFrozen() || bot->IsPolymorphed() || (bot->isDead() && !bot->HasPlayerFlag(PLAYER_FLAGS_GHOST)) ||
        bot->IsBeingTeleported() || bot->HasConfuseAura() || bot->IsCharmed() || bot->HasStunAura() ||
        bot->IsInFlight() || bot->HasUnitState(UNIT_STATE_LOST_CONTROL))
        return false;

    return true;
}

bool SetBehindTargetAction::Execute(Event /*event*/)
{
    Unit* target = AI_VALUE(Unit*, "current target");
    if (!target)
        return false;

    if (target->GetVictim() == bot)
        return false;

    if (!bot->IsWithinMeleeRange(target) || target->isMoving())
        return false;

    float deltaAngle = Position::NormalizeOrientation(target->GetOrientation() - target->GetAngle(bot));
    if (deltaAngle > M_PI)
        deltaAngle -= 2.0f * M_PI;  // -PI..PI

    float tolerable = M_PI_2;

    if (fabs(deltaAngle) > tolerable)
        return false;

    float goodAngle1 = Position::NormalizeOrientation(target->GetOrientation() + M_PI * 3 / 5);
    float goodAngle2 = Position::NormalizeOrientation(target->GetOrientation() - M_PI * 3 / 5);

    return MoveRoundTarget(target, goodAngle1, goodAngle2);
}

bool MoveOutOfCollisionAction::Execute(Event /*event*/)
{
    float angle = M_PI * 2000 / frand(1.f, 1000.f);
    float distance = sPlayerbotAIConfig.FollowDistance;
    return MoveTo(bot->GetMapId(), bot->GetPositionX() + cos(angle) * distance,
                  bot->GetPositionY() + sin(angle) * distance, bot->GetPositionZ());
}

bool MoveOutOfCollisionAction::isUseful()
{
    // do not avoid collision on vehicle
    if (botAI->IsInVehicle())
        return false;

    return AI_VALUE2(bool, "collision", "self target") &&
           botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest friendly players")->Get().size() < 15;
}

bool MoveOutOfHarmfulLiquidAction::isUseful()
{
    constexpr uint32 SEARCH_RETRY_MS = 3 * IN_MILLISECONDS;

    if (botAI->IsInVehicle() || !botAI->CanMove())
        return false;

    if (_lastFailedMs && GetMSTimeDiffToNow(_lastFailedMs) < SEARCH_RETRY_MS)
        return false;

    return ServerFacade::instance().IsHarmfulLiquid(bot->GetLiquidData()) &&
           !IsWaitingForLastMove(MovementPriority::MOVEMENT_FORCED);
}

bool MoveOutOfHarmfulLiquidAction::isPossible()
{
    constexpr uint32 SPOT_REUSE_MS = 1 * IN_MILLISECONDS;
    constexpr float SPOT_REUSE_DISTANCE = 1.0f;

    // A multiplier can stop the move after this check. Then use the same spot again for a short time.
    if (_lastFoundMs && GetMSTimeDiffToNow(_lastFoundMs) < SPOT_REUSE_MS &&
        bot->GetExactDist(_searchOrigin) < SPOT_REUSE_DISTANCE)
        return true;

    if (FindDryGround())
    {
        _searchOrigin.Relocate(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        _lastFoundMs = getMSTime();
        return true;
    }

    _lastFoundMs = 0;
    _lastFailedMs = getMSTime();
    return false;
}

bool MoveOutOfHarmfulLiquidAction::Execute(Event /*event*/)
{
    _lastFoundMs = 0;
    bot->CastStop();
    if (!MoveTo(bot->GetMapId(), _dryGround.GetPositionX(), _dryGround.GetPositionY(), _dryGround.GetPositionZ(), false,
                false, false, true, MovementPriority::MOVEMENT_FORCED, true))
    {
        _lastFailedMs = getMSTime();
        return false;
    }

    // Hold the AI for the move. Otherwise, a rotation or facing action can stop the bot in the lava.
    constexpr uint32 MAX_ESCAPE_HOLD_MS = 2 * IN_MILLISECONDS;
    float const speed = std::max(bot->GetSpeed(bot->isSwimming() ? MOVE_SWIM : MOVE_RUN), 0.1f);
    float const travelMs = IN_MILLISECONDS * bot->GetExactDist(_dryGround) / speed;
    botAI->SetNextCheckDelay(std::min(MAX_ESCAPE_HOLD_MS, uint32(travelMs)));

    return true;
}

bool MoveOutOfHarmfulLiquidAction::FindDryGround()
{
    static constexpr std::array<float, 12> RING_RADII = {2.0f,  4.0f,  6.0f,  9.0f,  12.0f, 16.0f,
                                                         20.0f, 25.0f, 30.0f, 40.0f, 50.0f, 60.0f};
    constexpr uint32 DIRECTIONS = 16;
    constexpr float MAX_FLOOR_STEP = 5.0f;
    // The core searches for navmesh in this distance from the start of a path.
    constexpr float MAX_NAVMESH_OFFSET = 3.0f;

    Map* map = bot->GetMap();
    if (!map)
        return false;

    float const botX = bot->GetPositionX();
    float const botY = bot->GetPositionY();
    // A bot that falls into the liquid goes to the bottom. The shore can be far above the bottom.
    float const surfaceZ = std::max(bot->GetPositionZ(), bot->GetLiquidData().Level);

    // In each ring, try the points in the direction of the master first. The bot goes there next.
    float startAngle = bot->GetOrientation() + static_cast<float>(M_PI);
    if (Player* master = botAI->GetMaster())
    {
        if (master != bot && master->IsInMap(bot))
            startAngle = bot->GetAngle(master);
    }

    bool found = false;
    float const angleStep = 2.0f * static_cast<float>(M_PI) / DIRECTIONS;
    for (float const radius : RING_RADII)
    {
        // Refuse a floor more than 45 degrees or 5 yd above or below the surface, for example a ledge or a cliff.
        float const maxStep = std::min(radius, MAX_FLOOR_STEP);
        for (uint32 i = 0; i < DIRECTIONS; ++i)
        {
            // Steps from the start angle: 0, -1, +1, -2, +2, ...
            int32 const offset = (i % 2) ? -static_cast<int32>((i + 1) / 2) : static_cast<int32>(i / 2);
            float const angle = startAngle + offset * angleStep;
            float const pointX = botX + std::cos(angle) * radius;
            float const pointY = botY + std::sin(angle) * radius;

            float const floorZ =
                map->GetHeight(bot->GetPhaseMask(), pointX, pointY, surfaceZ + maxStep, true, 2 * MAX_FLOOR_STEP);
            if (floorZ <= INVALID_HEIGHT || std::abs(floorZ - surfaceZ) > maxStep)
                continue;

            if (ServerFacade::instance().IsHarmfulLiquidAt(bot, pointX, pointY, floorZ))
                continue;

            if (!bot->IsWithinLOS(pointX, pointY, floorZ))
                continue;

            // Follow does not move a bot that has no navmesh near it. Use such a point only if there is no other.
            float horizontal = 0.0f;
            float vertical = 0.0f;
            bool const hasNavMesh =
                WorldPosition(bot->GetMapId(), pointX, pointY, floorZ).GetNavMeshOffset(bot, horizontal, vertical) &&
                horizontal <= MAX_NAVMESH_OFFSET && std::abs(vertical) <= MAX_FLOOR_STEP;
            if (hasNavMesh || !found)
                _dryGround.Relocate(pointX, pointY, floorZ);

            if (hasNavMesh)
                return true;

            found = true;
        }
    }

    return found;
}

bool MoveOutOfDarkWaterAction::Execute(Event /*event*/)
{
    if (!botAI->IsInDarkWater())
        return false;

    PlayerbotAI::WaterEscapeState& state = botAI->WaterEscape;
    bool const hasTarget = state.Target != WorldPosition();
    uint32 const sinceCheck = GetMSTimeDiffToNow(state.TargetCheckMs);
    // A failed search retries after 10s (each attempt scans up to 144 surface samples); a
    // chosen target is kept for 8s so movement stays on one heading instead of being
    // rewritten on every scan.
    if ((!hasTarget && (sinceCheck > DARK_WATER_SEARCH_RETRY_MS || !state.Searched)) ||
        (hasTarget && sinceCheck > DARK_WATER_TARGET_KEEP_MS))
    {
        WorldPosition const previous = state.Target;
        WorldPosition const next = botAI->FindDarkWaterEscapeTarget();
        // Ignore small shifts of the sampled point to avoid oscillation between steps.
        if (next != previous && (next == WorldPosition() || previous == WorldPosition() ||
                                 next.GetExactDist(previous) > DARK_WATER_TARGET_SHIFT))
        {
            state.Target = next;
            state.Step = WorldPosition();
            state.StepSplineId = 0;
            if (next != WorldPosition())
            {
                LOG_DEBUG("playerbots", "[AI] {} escaping dark water via ({:.0f},{:.0f},{:.0f})",
                          bot->GetName(), next.GetPositionX(), next.GetPositionY(), next.GetPositionZ());
            }
        }
        state.TargetCheckMs = getMSTime();
        state.Searched = true;
    }

    if (state.Target == WorldPosition())
        return false;

    // Keep the step destination stable until it is reached or the target changed.
    bool stepChanged = false;
    if (state.Step == WorldPosition() || bot->GetExactDist(state.Step) < DARK_WATER_STEP_REACHED)
    {
        stepChanged = true;
        float const dx = state.Target.GetPositionX() - bot->GetPositionX();
        float const dy = state.Target.GetPositionY() - bot->GetPositionY();
        float const len = std::sqrt(dx * dx + dy * dy);
        if (len <= DARK_WATER_STEP_LENGTH)
        {
            // The final step is the target itself; keep the Z that made it safe.
            state.Step = state.Target;
        }
        else if (len > MIN_MOVE_DISTANCE)
        {
            float const f = DARK_WATER_STEP_LENGTH / len;
            float const x = bot->GetPositionX() + dx * f;
            float const y = bot->GetPositionY() + dy * f;

            // Follow the surface at the step instead of a straight 3D interpolation: a rising
            // shore would otherwise put the step below the terrain and fail its own LOS check.
            float const groundZ = bot->GetMap()->GetHeight(bot->GetPhaseMask(), x, y, MAX_HEIGHT);
            float const waterZ = bot->GetMap()->GetWaterLevel(x, y);
            float z = bot->GetPositionZ();
            if (groundZ != INVALID_HEIGHT || waterZ != INVALID_HEIGHT)
                z = std::max(groundZ, waterZ);

            state.Step = WorldPosition(bot->GetMapId(), x, y, z);
        }
    }

    if (stepChanged)
        state.StepSplineId = 0;

    if (state.Step == WorldPosition())
        return false;

    auto segmentBlocked = [&](G3D::Vector3 const& from, G3D::Vector3 const& to)
    {
        float const collisionHeight = bot->GetCollisionHeight();
        if (!bot->GetMap()->isInLineOfSight(from.x, from.y, from.z + collisionHeight, to.x, to.y,
                                            to.z + collisionHeight, bot->GetPhaseMask(), LINEOFSIGHT_ALL_CHECKS,
                                            VMAP::ModelIgnoreFlags::Nothing))
            return true;

        float const dx = to.x - from.x;
        float const dy = to.y - from.y;
        float const dz = to.z - from.z;
        float const distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        uint32 const samples = std::max<uint32>(2, static_cast<uint32>(std::ceil(distance / DARK_WATER_SAMPLE_STEP)));
        for (uint32 i = 1; i <= samples; ++i)
        {
            float const f = float(i) / float(samples);
            float const x = from.x + dx * f;
            float const y = from.y + dy * f;
            float const groundZ = bot->GetMap()->GetHeight(bot->GetPhaseMask(), x, y, MAX_HEIGHT);
            if (groundZ == INVALID_HEIGHT)
                continue;

            float const lineZ = from.z + dz * f;
            if (groundZ > lineZ + DARK_WATER_TERRAIN_CLEARANCE)
                return true;
        }
        return false;
    };

    auto pathBlocked = [&](Movement::PointsArray const& candidatePath)
    {
        if (candidatePath.size() < 2)
            return true;

        for (size_t i = 1; i < candidatePath.size(); ++i)
        {
            if (segmentBlocked(candidatePath[i - 1], candidatePath[i]))
                return true;
        }
        return false;
    };

    auto rejectTarget = [&]()
    {
        state.BlockedTargets.emplace_back(state.Target, getMSTime());
        if (state.BlockedTargets.size() > DARK_WATER_BLOCKED_TARGETS)
            state.BlockedTargets.erase(state.BlockedTargets.begin());

        state.Target = WorldPosition();
        state.Step = WorldPosition();
        state.TargetCheckMs = 0;
        state.StepSplineId = 0;
        state.Searched = false;
    };

    // Only the spline accepted for this step owns the escape. Validate a relaunched spline
    // before trusting it; another action's motion falls through to a fresh check.
    if (!stepChanged && state.StepSplineId != 0 && bot->isMoving() && bot->movespline && !bot->movespline->Finalized())
    {
        if (bot->movespline->GetId() == state.StepSplineId)
            return true;

        G3D::Vector3 const destination = bot->movespline->FinalDestination();
        bool const sameStep =
            WorldPosition(bot->GetMapId(), destination.x, destination.y, destination.z).GetExactDist(state.Step) <=
            DARK_WATER_STEP_REACHED;
        MovementGeneratorType const generatorType = bot->GetMotionMaster()->GetCurrentMovementGeneratorType();
        if (sameStep && (generatorType == ESCORT_MOTION_TYPE || generatorType == POINT_MOTION_TYPE))
        {
            Movement::PointsArray activePath;
            auto const& spline = bot->movespline->_Spline();
            for (int32 i = spline.first(); i <= spline.last(); ++i)
                activePath.push_back(spline.getPoint(i));

            if (!pathBlocked(activePath))
            {
                state.StepSplineId = bot->movespline->GetId();
                return true;
            }

            bot->StopMoving();
            rejectTarget();
            return false;
        }
    }

    MovementPriority const priority = MovementPriority::MOVEMENT_FORCED;
    if (!IsMovingAllowed() ||
        !IsMoveAccepted(state.Step.GetPositionX(), state.Step.GetPositionY(), state.Step.GetPositionZ(), priority))
    {
        state.StepSplineId = 0;
        return false;
    }

    // Validate the exact path submitted to the spline, including a truncated route that makes
    // no progress toward the step and the straight fallback when no path exists. Replace the
    // normalized start point with the bot's actual position before validation.
    Movement::PointsArray path;
    PathGenerator pathGenerator(bot);
    pathGenerator.CalculatePath(state.Step.GetPositionX(), state.Step.GetPositionY(), state.Step.GetPositionZ(), false);
    PathType const pathType = pathGenerator.GetPathType();
    bool const hasGeneratedPath = !(pathType & PATHFIND_NOPATH) && pathGenerator.GetPath().size() >= 2;
    if (hasGeneratedPath)
    {
        path = pathGenerator.GetPath();
        path.front() = G3D::Vector3(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    }
    else
    {
        path.emplace_back(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        path.emplace_back(state.Step.GetPositionX(), state.Step.GetPositionY(), state.Step.GetPositionZ());
    }

    bool blocked = pathBlocked(path);
    if (!blocked && hasGeneratedPath && (pathType & PATHFIND_INCOMPLETE) != 0)
    {
        WorldPosition const botPosition(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
        WorldPosition const pathEnd(bot->GetMapId(), path.back().x, path.back().y, path.back().z);
        float const botDistance = botPosition.GetExactDist(state.Step);
        float const endDistance = pathEnd.GetExactDist(state.Step);
        blocked = endDistance >= botDistance - DARK_WATER_PATH_PROGRESS_EPSILON;
    }

    if (blocked)
    {
        rejectTarget();
        return false;
    }

    bool const moved = MoveToValidatedPath(path, priority);
    if (moved)
    {
        state.Step = WorldPosition(bot->GetMapId(), path.back().x, path.back().y, path.back().z);
        state.StepSplineId = bot->movespline ? bot->movespline->GetId() : 0;
    }
    else
        state.StepSplineId = 0;
    return moved;
}

bool MoveOutOfDarkWaterAction::isUseful()
{
    return !botAI->IsInVehicle() && botAI->CanMove() && botAI->IsInDarkWater();
}

bool RelocateOutOfDarkWaterAction::Execute(Event /*event*/)
{
    if (!botAI->IsInDarkWater())
        return false;

    PlayerbotAI::WaterEscapeState& state = botAI->WaterEscape;
    if (state.Target != WorldPosition() || !state.Searched)
        return false;

    LOG_DEBUG("playerbots", "[AI] {} found no dark-water escape within 240 yd; random teleport", bot->GetName());
    WorldPosition const before(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    sRandomPlayerbotMgr.RandomTeleportForLevel(bot, false);
    if (bot->IsBeingTeleported() || bot->GetExactDist(before) > 1.0f)
    {
        state = PlayerbotAI::WaterEscapeState{};
        return true;
    }

    // Refused (group, battleground queue, root, nearby player): retry after the shared cooldown.
    state.RelocateCheckMs = getMSTime();
    return false;
}

bool RelocateOutOfDarkWaterAction::isUseful()
{
    if (botAI->IsInVehicle() || !botAI->CanMove() || !botAI->IsInDarkWater())
        return false;

    PlayerbotAI::WaterEscapeState const& state = botAI->WaterEscape;
    if (state.Target != WorldPosition() || !state.Searched)
        return false;

    return state.RelocateCheckMs == 0 || GetMSTimeDiffToNow(state.RelocateCheckMs) > DARK_WATER_SEARCH_RETRY_MS;
}

bool MoveRandomAction::Execute(Event /*event*/)
{
    float distance = sPlayerbotAIConfig.TooCloseDistance + urand(10, 30);

    Map* map = bot->GetMap();
    for (int i = 0; i < 3; ++i)
    {
        float x = bot->GetPositionX();
        float y = bot->GetPositionY();
        float z = bot->GetPositionZ();
        float angle = (float)rand_norm() * static_cast<float>(M_PI);
        x += urand(0, distance) * cos(angle);
        y += urand(0, distance) * sin(angle);

        if (!bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(),
                                                            bot->GetPositionZ(), x, y, z))
            continue;
        if (map->IsInWater(bot->GetPhaseMask(), x, y, z, bot->GetCollisionHeight()))
            continue;

        bool moved = MoveTo(bot->GetMapId(), x, y, z, false, false, false, true);
        if (moved)
            return true;
    }

    return false;
}

bool MoveRandomAction::isUseful() { return !AI_VALUE(GuidPosition, "rpg target"); }

bool MoveInsideAction::Execute(Event /*event*/) { return MoveInside(bot->GetMapId(), x, y, bot->GetPositionZ(), distance); }

bool RotateAroundTheCenterPointAction::Execute(Event /*event*/)
{
    uint32 next_point = GetCurrWaypoint();
    if (MoveTo(bot->GetMapId(), waypoints[next_point].first, waypoints[next_point].second, bot->GetPositionZ(), false,
               false, false, false, MovementPriority::MOVEMENT_COMBAT))
    {
        call_counters += 1;
        return true;
    }
    return false;
}

bool MoveFromGroupAction::Execute(Event event)
{
    float distance = atoi(event.getParam().c_str());
    if (!distance)
        distance = 20.0f;  // flee distance from config is too small for this
    return MoveFromGroup(distance);
}

bool MoveAwayFromCreatureAction::Execute(Event /*event*/)
{
    GuidVector targets = AI_VALUE(GuidVector, "nearest npcs");

    // Find all creatures with the specified Id
    std::vector<Unit*> creatures;
    for (auto const& guid : targets)
    {
        Unit* unit = botAI->GetUnit(guid);
        if (unit && (alive && unit->IsAlive()) && unit->GetEntry() == creatureId)
        {
            creatures.push_back(unit);
        }
    }

    if (creatures.empty())
    {
        return false;
    }

    // Search for a safe position
    const int directions = 8;
    const float increment = 3.0f;
    float bestX = bot->GetPositionX();
    float bestY = bot->GetPositionY();
    float bestZ = bot->GetPositionZ();
    float maxSafetyScore = -1.0f;

    for (int i = 0; i < directions; ++i)
    {
        float angle = (i * 2 * M_PI) / directions;
        for (float distance = increment; distance <= 30.0f; distance += increment)
        {
            float moveX = bot->GetPositionX() + distance * cos(angle);
            float moveY = bot->GetPositionY() + distance * sin(angle);
            float moveZ = bot->GetPositionZ();

            // Check creature distance constraints
            bool isSafeFromCreatures = true;
            float minCreatureDist = std::numeric_limits<float>::max();
            for (Unit* creature : creatures)
            {
                float dist = creature->GetExactDist2d(moveX, moveY);
                if (dist < range)
                {
                    isSafeFromCreatures = false;
                    break;
                }
                if (dist < minCreatureDist)
                {
                    minCreatureDist = dist;
                }
            }

            if (isSafeFromCreatures && bot->IsWithinLOS(moveX, moveY, moveZ))
            {
                // A simple safety score: the minimum distance to any creature. Higher is better.
                if (minCreatureDist > maxSafetyScore)
                {
                    maxSafetyScore = minCreatureDist;
                    bestX = moveX;
                    bestY = moveY;
                    bestZ = moveZ;
                }
            }
        }
    }

    // Move to the best position found
    if (maxSafetyScore > 0.0f)
    {
        return MoveTo(bot->GetMapId(), bestX, bestY, bestZ, false, false, false, false,
                      MovementPriority::MOVEMENT_COMBAT);
    }

    return false;
}

bool MoveAwayFromCreatureAction::isPossible() { return bot->CanFreeMove(); }

bool MoveAwayFromPlayerWithDebuffAction::Execute(Event /*event*/)
{
    Group* const group = bot->GetGroup();

    if (!group)
        return false;

    std::vector<Player*> debuffedPlayers;

    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* player = gref->GetSource();
        if (player && player->IsAlive() && player->HasAura(spellId))
        {
            debuffedPlayers.push_back(player);
        }
    }

    if (debuffedPlayers.empty())
    {
        return false;
    }

    // Search for a safe position
    const int directions = 8;
    const float increment = 3.0f;
    float bestX = bot->GetPositionX();
    float bestY = bot->GetPositionY();
    float bestZ = bot->GetPositionZ();
    float maxSafetyScore = -1.0f;

    for (int i = 0; i < directions; ++i)
    {
        float angle = (i * 2 * M_PI) / directions;
        for (float distance = increment; distance <= (range + 5.0f); distance += increment)
        {
            float moveX = bot->GetPositionX() + distance * cos(angle);
            float moveY = bot->GetPositionY() + distance * sin(angle);
            float moveZ = bot->GetPositionZ();

            // Check creature distance constraints
            bool isSafeFromDebuffedPlayer = true;
            float minDebuffedPlayerDistance = std::numeric_limits<float>::max();
            for (Unit* debuffedPlayer : debuffedPlayers)
            {
                float dist = debuffedPlayer->GetExactDist2d(moveX, moveY);
                if (dist < range)
                {
                    isSafeFromDebuffedPlayer = false;
                    break;
                }
                if (dist < minDebuffedPlayerDistance)
                {
                    minDebuffedPlayerDistance = dist;
                }
            }

            if (isSafeFromDebuffedPlayer && bot->IsWithinLOS(moveX, moveY, moveZ))
            {
                // A simple safety score: the minimum distance to any debuffed player. Higher is better.
                if (minDebuffedPlayerDistance > maxSafetyScore)
                {
                    maxSafetyScore = minDebuffedPlayerDistance;
                    bestX = moveX;
                    bestY = moveY;
                    bestZ = moveZ;
                }
            }
        }
    }

    // Move to the best position found
    if (maxSafetyScore > 0.0f)
    {
        return MoveTo(bot->GetMapId(), bestX, bestY, bestZ, false, false, false, false,
                      MovementPriority::MOVEMENT_COMBAT, true);
    }

    return false;
}

bool MoveAwayFromPlayerWithDebuffAction::isPossible()
{
    return bot->CanFreeMove();
}

// Makes a TravelPath from start to end. It uses the cached path when it is still valid, a
// node graph route for long trips or trips to a different map, and an mmap probe for all others.
TravelPath MovementAction::ResolveMovePath(WorldPosition startPos, WorldPosition endPos, LastMovement& lastMove,
                                           bool normalOnly)
{
    bool const crossMap = startPos.GetMapId() != endPos.GetMapId();

    float const totalDistance = startPos.distance(endPos);
    float const maxDistChange = totalDistance * 0.1f;

    // 8.1 Check if the bot has a cached path, and if the bot can still use it (same map or on a transport).
    float const joinDistSq = sPlayerbotAIConfig.ReactDistance * sPlayerbotAIConfig.ReactDistance;
    auto const nearCache = [&]()
    {
        for (PathNodePoint const& p : lastMove.lastPath.GetPathRef())
            if (p.point.GetMapId() == startPos.GetMapId() && p.point.GetExactDistSq(startPos) <= joinDistSq)
                return true;
        return false;
    };
    bool const cacheUsable =
        !lastMove.lastPath.empty() &&
        (bot->GetTransport() || (lastMove.lastPath.getFront().GetMapId() == startPos.GetMapId() && nearCache()));

    // 10% reuse: if the end of the cached path is near the new destination, return the cached path.
    if (cacheUsable &&
        lastMove.lastPath.getBack().distance(endPos) < maxDistChange)
        return lastMove.lastPath;

    // Check if the bot must use the travel node system to arrive at the destination.
    // A long path goes to a different map or farther than sight. All other paths use an mmap probe.
    bool const needsLongPath =
        crossMap || // between maps
        totalDistance > sPlayerbotAIConfig.SightDistance || // farther than the pathfinding distance
        (startPos.GetMapId() == MAP_EBON_HOLD && // In Ebon Hold, with a large vertical distance.
         std::fabs(startPos.GetPositionZ() - endPos.GetPositionZ()) > 20.0f);

    TravelPath out;

    bool const noMesh = !crossMap && !DisableMgr::IsPathfindingEnabled(bot->GetMap());

    bool const usedGraph = !noMesh && needsLongPath &&
                           !sTravelNodeMap.getNodes().empty() && !bot->InBattleground();
    char const* resolveMethod = usedGraph ? "graph" : "probe";

    bool const ignoring = bot->HasUnitState(UNIT_STATE_IGNORE_PATHFINDING);
    if (ignoring)
        bot->ClearUnitState(UNIT_STATE_IGNORE_PATHFINDING);

    if (usedGraph)
        out = sTravelNodeMap.GetFullPath(startPos, endPos, bot);
    else if (!noMesh)
    {
        std::vector<WorldPosition> probe = startPos.getPathTo(endPos, bot);
        if (probe.size() > 1)
            out.addPath(probe);
    }

    if (ignoring)
        bot->AddUnitState(UNIT_STATE_IGNORE_PATHFINDING);

    // Check if the new path goes nearer to the destination than the old path.
    bool const keepCache = cacheUsable && !out.empty() &&
        lastMove.lastPath.getBack().distance(endPos) + sPlayerbotAIConfig.TargetPosRecalcDistance <
            out.getBack().distance(endPos);

    if (keepCache)
    {
        out = lastMove.lastPath;
        resolveMethod = "cache-kept";
    }
    else if (!out.empty())
        lastMove.lastCompletedTransportEntry = 0;

    // If the bot has no path to a different map, do not use a beeline.
    if (out.empty() && crossMap)
    {
        LOG_DEBUG("playerbots",
                  "[TravelGate] {} {} no cross-map graph route: map {} "
                  "({:.0f},{:.0f},{:.0f}) -> map {} ({:.0f},{:.0f},{:.0f})",
                  bot->GetName(), bot->GetGUID().ToString(),
                  startPos.GetMapId(), startPos.GetPositionX(),
                  startPos.GetPositionY(), startPos.GetPositionZ(),
                  endPos.GetMapId(), endPos.GetPositionX(),
                  endPos.GetPositionY(), endPos.GetPositionZ());
        return {};
    }

    // A caller that requires a full path gets no beeline.
    if (out.empty() && normalOnly && !noMesh)
    {
        LOG_DEBUG("playerbots",
                  "[TravelGate] {} {} no path, normal_only refuses the beeline {:.0f}y: map {} "
                  "({:.0f},{:.0f},{:.0f}) -> ({:.0f},{:.0f},{:.0f})",
                  bot->GetName(), bot->GetGUID().ToString(), totalDistance, startPos.GetMapId(),
                  startPos.GetPositionX(), startPos.GetPositionY(), startPos.GetPositionZ(), endPos.GetPositionX(),
                  endPos.GetPositionY(), endPos.GetPositionZ());
        return {};
    }

    // The last fallback: a single point at the destination. Thus the caller
    // always has a move to dispatch.
    if (out.empty())
    {
        // Beeline fallback when the path fails.
        if (!usedGraph && !noMesh && totalDistance > sPlayerbotAIConfig.SightDistance)
            LOG_DEBUG("playerbots",
                      "[TravelGate] {} {} no path, beelining {:.0f}y: map {} "
                      "({:.0f},{:.0f},{:.0f}) -> map {} ({:.0f},{:.0f},{:.0f}) (mmap probe failed)",
                      bot->GetName(), bot->GetGUID().ToString(), totalDistance,
                      startPos.GetMapId(), startPos.GetPositionX(),
                      startPos.GetPositionY(), startPos.GetPositionZ(),
                      endPos.GetMapId(), endPos.GetPositionX(),
                      endPos.GetPositionY(), endPos.GetPositionZ());
        out.addPoint(endPos);
        resolveMethod = noMesh ? "beeline-nomesh" : "beeline";
    }

    if (sPlayerbotAIConfig.HasLog("pathfind_result.csv"))
    {
        std::ostringstream logRow;
        logRow << sPlayerbotAIConfig.GetTimestampStr() << "," << bot->GetName() << ","
               << startPos.GetMapId() << "," << startPos.GetPositionX() << ","
               << startPos.GetPositionY() << "," << startPos.GetPositionZ() << ","
               << endPos.GetMapId() << "," << endPos.GetPositionX() << ","
               << endPos.GetPositionY() << "," << endPos.GetPositionZ() << ","
               << totalDistance << "," << resolveMethod << "," << out.getPointPath().size();
        sPlayerbotAIConfig.Log("pathfind_result.csv", logRow.str().c_str());
    }

    return out;
}

// Clears the ride record when the bot is not on its recorded transport.
void MovementAction::WaitForTransport()
{
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");

    lastMove.rideBoardedAt = WorldPosition();
    lastMove.rideSettled = false;

    if (!lastMove.lastTransportEntry)
        return;

    // Clear the record only here: lastTransportEntry also enables the ejection guard of the UpdateAI auto-sync.
    Transport* transport = bot->GetTransport();
    if (!transport || transport->GetEntry() != lastMove.lastTransportEntry)
    {
        lastMove.lastCompletedTransportEntry = lastMove.lastTransportEntry;
        lastMove.lastTransportEntry = 0;
    }
}

// Returns true when the special step used the tick.
bool MovementAction::HandleSpecialMovement(TravelPath& path)
{
    if (path.empty())
        return false;

    PathNodePoint const& cur = path[0];
    bool const hasNext = path.size() > 1;

    // The head is special. Dispatch for the type of the head segment.
    switch (cur.type)
    {
        case PathNodeType::NODE_STATIC_PORTAL:
        {
            if (!cur.entry)
                return false;

            // Make sure that the GO template is a teleport spellcaster. This rejects
            // portal entries with an incorrect label before the bot sends a CMSG.
            GameObjectTemplate const* goInfo = sObjectMgr->GetGameObjectTemplate(cur.entry);
            if (!goInfo || (goInfo->type != GAMEOBJECT_TYPE_SPELLCASTER &&
                            goInfo->type != GAMEOBJECT_TYPE_GOOBER))
                return false;

            // The spell is in a different union field for each GO type. For a GOOBER, data0 is the lockId.
            uint32 const spellId = goInfo->type == GAMEOBJECT_TYPE_GOOBER
                                       ? goInfo->goober.spellId
                                       : goInfo->spellcaster.spellId;
            SpellInfo const* spellInfo = SpellMgr::instance()->GetSpellInfo(spellId);
            if (!spellInfo)
                return false;

            // Some portal GOs cast a spell that triggers the teleport spell.
            if (spellInfo->Effects[0].TriggerSpell)
            {
                if (SpellInfo const* triggered =
                        sSpellMgr->GetSpellInfo(spellInfo->Effects[0].TriggerSpell))
                    spellInfo = triggered;
            }

            if (!spellInfo->HasEffect(SPELL_EFFECT_TELEPORT_UNITS) && !spellInfo->HasEffect(SPELL_EFFECT_SCRIPT_EFFECT))
                return false;

            // A flying bot dismounts only when it is 10y or less above the ground.
            if (bot->IsMounted())
            {
                if (bot->IsFlying())
                {
                    float const groundZ = bot->GetMap()->GetHeight(
                        bot->GetPhaseMask(),
                        bot->GetPositionX(),
                        bot->GetPositionY(),
                        bot->GetPositionZ());
                    if (bot->GetPositionZ() - groundZ > 10.0f)
                        return false;
                }
                bot->Dismount();
            }
            // Some shapeshift forms block the GO interaction.
            botAI->RemoveShapeshift();

            GuidVector nearGOs = AI_VALUE(GuidVector, "nearest game objects");
            for (ObjectGuid const& guid : nearGOs)
            {
                GameObject* go = botAI->GetGameObject(guid);
                if (!go || go->GetEntry() != cur.entry)
                    continue;
                // AC has no "any type" value here. Give the real type, so that GOOBER portals also pass.
                if (!bot->GetGameObjectIfCanInteractWith(guid,
                        static_cast<GameobjectTypes>(go->GetGoType())))
                    continue;

                WorldPacket packet(CMSG_GAMEOBJ_USE);
                packet << guid;
                bot->GetSession()->QueuePacket(new WorldPacket(packet));
                return true;
            }
            return false;
        }

        case PathNodeType::NODE_AREA_TRIGGER:
        {
            if (cur.entry)
            {
                // The client sends CMSG_AREATRIGGER when it enters a trigger. A bot has no client, thus send it
                // here. Until the bot is in the trigger, the caller continues the walk to the trigger.
                AreaTrigger const* at = sObjectMgr->GetAreaTrigger(cur.entry);
                if (!at || !sObjectMgr->GetAreaTriggerTeleport(cur.entry) || !bot->IsInAreaTriggerRadius(at))
                    return false;

                WorldPacket packet(CMSG_AREATRIGGER);
                packet << cur.entry;
                bot->GetSession()->HandleAreaTriggerOpcode(packet);
                return true;
            }
            // The stored orientation of the next point is the exit direction.
            if (hasNext)
            {
                PathNodePoint const& dst = path[1];
                return bot->TeleportTo(dst.point.GetMapId(),
                                       dst.point.GetPositionX(),
                                       dst.point.GetPositionY(),
                                       dst.point.GetPositionZ(),
                                       dst.point.GetOrientation());
            }
            return false;
        }

        case PathNodeType::NODE_TRANSPORT:
            return false;

        default:
            break;
    }

    // The head is not special. Check the next step for the board and taxi handlers.
    if (!hasNext)
        return false;

    PathNodePoint const& next = path[1];
    switch (next.type)
    {
        case PathNodeType::NODE_TRANSPORT:
        {
            if (!next.entry)
                return false;
            Map* map = bot->GetMap();
            if (!map)
                return false;

            // Ship route points are at water level, below the deck. A probe at the stored z misses the hull.
            Transport* transport = GetTransportForPosTolerant(
                map, bot, bot->GetPhaseMask(),
                next.point.GetPositionX(),
                next.point.GetPositionY(),
                std::max(next.point.GetPositionZ(), bot->GetPositionZ()));
            if (transport && transport->GetEntry() == next.entry)
            {
                if (BoardTransport(transport) == TransportStep::Done)
                    AI_VALUE(LastMovement&, "last movement").lastTransportEntry = next.entry;
            }
            else
            {
                // The transport is not at the dock. Stand still and wait. Do not
                // send a walk spline to the boarding point at each tick (dock jitter).
                bot->StopMoving();
            }

            botAI->SetNextCheckDelay(1000);
            return true;
        }

        case PathNodeType::NODE_FLIGHTPATH:
        {
            if (!next.entry)
                return false;

            TravelMgr::FlightMasterInfo const* fmInfo =
                sTravelMgr.GetNearestFlightMasterInfo(bot);
            if (!fmInfo)
                return false;

            // The low-guid of a creature in the world is not its DB spawn id. Find the creature by entry.
            Creature* flightMaster =
                bot->FindNearestCreature(fmInfo->templateEntry, 50.0f);
            if (!flightMaster || !flightMaster->IsAlive())
                return false;

            // Move to the live creature. Some stored node points are out of interaction range (Booty Bay: 11y).
            if (bot->GetDistance(flightMaster) > INTERACTION_DISTANCE || !bot->IsWithinLOSInMap(flightMaster))
            {
                return MoveTo(flightMaster->GetMapId(),
                              flightMaster->GetPositionX(),
                              flightMaster->GetPositionY(),
                              flightMaster->GetPositionZ());
            }

            // path[1] is only the next point on the departure side. The arrival is the last NODE_FLIGHTPATH point.
            size_t lastFlightIdx = 1;
            while (lastFlightIdx + 1 < path.size() &&
                   path[lastFlightIdx + 1].type == PathNodeType::NODE_FLIGHTPATH)
                ++lastFlightIdx;
            PathNodePoint const& arrival = path[lastFlightIdx];

            uint32 fromTaxi = sObjectMgr->GetNearestTaxiNode(
                cur.point.GetPositionX(), cur.point.GetPositionY(),
                cur.point.GetPositionZ(), cur.point.GetMapId(),
                bot->GetTeamId());
            uint32 toTaxi = sObjectMgr->GetNearestTaxiNode(
                arrival.point.GetPositionX(), arrival.point.GetPositionY(),
                arrival.point.GetPositionZ(), arrival.point.GetMapId(),
                bot->GetTeamId());
            if (!fromTaxi || !toTaxi || fromTaxi == toTaxi)
                return false;

            std::vector<uint32> route = sTravelNodeMap.FindTaxiPath(fromTaxi, toTaxi);
            if (route.empty())
                return false;

            botAI->RemoveShapeshift();
            if (bot->IsMounted())
                bot->Dismount();

            // First, learn the departure taxi node (as NewRpg does). Thus the
            // activation does not fail on a node that the bot does not know.
            bot->GetSession()->SendLearnNewTaxiNode(flightMaster);

            // With the "gold" cheat, the bot gets money for the fare. Then its real money is set again.
            uint32 const botMoney = bot->GetMoney();
            if (botAI->HasCheat(BotCheatMask::gold))
                bot->SetMoney(10000000);

            bool const activated = bot->ActivateTaxiPathTo(route, flightMaster, 0);

            if (botAI->HasCheat(BotCheatMask::gold))
                bot->SetMoney(botMoney);

            if (!activated)
            {
                LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
                lastMove.flightRefusedUntil = time(nullptr) + FLIGHT_REFUSED_BAR_SECONDS;
                lastMove.lastPath.clear();
                bot->StopMoving();
                botAI->SetNextCheckDelay(1000);
                return true;
            }
            return true;
        }

        default:
            return false;
    }
}

WorldPosition MovementAction::GetLiftFloor(Transport* lift)
{
    return TravelNodeMap::GetLiftFloor(lift->GetEntry(), WorldPosition(lift));
}

bool MovementAction::IsStandingOnTransport(Transport* transport, Unit* unit)
{
    float z;
    return transport && unit &&
           GetHullHeight(transport, unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ(), 1.0f, z);
}

// GetTransportForPos with a small vertical tolerance. The deck height changes, and a probe at
// the exact z often misses the hull.
Transport* MovementAction::GetTransportForPosTolerant(Map* map, WorldObject* ref, uint32 phaseMask, float x, float y,
                                                      float z)
{
    if (!map || !ref)
        return nullptr;

    std::array<float, 4> const probes = { z, z + 0.5f, z + 1.5f, z - 0.5f };
    for (float const pz : probes)
    {
        if (Transport* transport = map->GetTransportForPos(phaseMask, x, y, pz, ref))
            return transport;
    }
    return nullptr;
}

// Probes the deck surface in steps from the transport center toward the bot. It finds a safe
// point where the bot can board.
bool MovementAction::FindBoardingPointOnTransport(Map* map, Transport* expectedTransport, WorldObject* ref,
    float refX, float refY, float refZ, float botX, float botY, float botZ, float& outX, float& outY, float& outZ)
{
    if (!map || !expectedTransport || !ref)
        return false;

    uint32 const phaseMask = ref->GetPhaseMask();
    if (GetTransportForPosTolerant(map, ref, phaseMask, refX, refY, refZ)
        != expectedTransport)
        return false;

    float const probeZ = std::max(refZ, botZ);
    float const dx2 = botX - refX;
    float const dy2 = botY - refY;
    float const dist2d = std::sqrt(dx2 * dx2 + dy2 * dy2);
    int32 const steps = std::clamp(static_cast<int32>(dist2d / 0.75f), 10, 28);
    float const dx = (botX - refX) / static_cast<float>(steps);
    float const dy = (botY - refY) / static_cast<float>(steps);

    if (map->GetTransportForPos(phaseMask, refX, refY, probeZ, ref) != expectedTransport)
        return false;

    int32 validSteps = 0;

    for (int32 i = 1; i <= steps; ++i)
    {
        float const px = refX + dx * i;
        float const py = refY + dy * i;
        Transport* const t = GetTransportForPosTolerant(map, ref, phaseMask, px, py, probeZ);
        if (t != expectedTransport)
            break;
        validSteps = i;
    }

    if (!validSteps)
        return false;

    // The last valid step is the deck edge, where a ship that moves loses the passenger first.
    // Use the inner third of the valid steps.
    int32 const boardStep = std::max(1, validSteps / 3);
    outX = refX + dx * boardStep;
    outY = refY + dy * boardStep;
    if (!GetHullHeight(expectedTransport, outX, outY, refZ, 3.0f, outZ))
        outZ = refZ;
    return true;
}

bool MovementAction::IsTransportStopped(Transport* transport)
{
    uint32 const now = getMSTime();
    if (dockingTransport != transport->GetGUID() || dockingPos.GetExactDist(transport) > 0.01f)
    {
        dockingTransport = transport->GetGUID();
        dockingPos.Relocate(transport);
        dockingSinceMs = now;
        return false;
    }

    return getMSTimeDiff(dockingSinceMs, now) >= 500;
}

WorldPosition MovementAction::GetStopDock(Transport* transport)
{
    if (stopDockSinceMs != dockingSinceMs)
    {
        stopDock = sTravelNodeMap.GetTransportDock(GetLiftFloor(transport), transport->GetEntry(),
                                                   TRANSPORT_BOARD_DISTANCE, transport->IsStaticTransport());
        stopDockSinceMs = dockingSinceMs;
    }

    return stopDock;
}

MovementAction::TransportStep MovementAction::BoardTransport(Transport* transport)
{
    if (!transport || !bot->GetMap())
        return TransportStep::NotReady;

    // At a larger distance, the bot must first walk to the dock. Use only the horizontal distance:
    // the origin of a zeppelin is 40-60y above the dock at the base of its tower.
    if (bot->GetExactDist2d(transport) > TRANSPORT_BOARD_DISTANCE)
    {
        boardStepping = false;
        return TransportStep::NotReady;
    }

    if (!ClearTransportState(transport))
    {
        WorldPosition& boardedAt = AI_VALUE(LastMovement&, "last movement").rideBoardedAt;
        if (!IsSet(boardedAt))
            boardedAt = WorldPosition(transport);
        boardStepping = false;
        return TransportStep::Done;
    }

    if (bot->isMoving())
        return TransportStep::Walking;

    if (!IsTransportStopped(transport))
    {
        boardStepping = false;
        return TransportStep::NotReady;
    }

    if (boardStepping)
    {
        if (bot->GetExactDist2d(boardTarget.GetPositionX(), boardTarget.GetPositionY()) < 1.5f &&
            IsStandingOnTransport(transport, bot))
        {
            transport->AddPassenger(bot, true);
            bot->StopMovingOnCurrentPos();

            if (IsSelfBot(bot))
                bot->TeleportTo(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                                bot->GetOrientation(), TELE_TO_NOT_LEAVE_TRANSPORT);

            EmitDebugMove("Transport:board", "deck", bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
            AI_VALUE(LastMovement&, "last movement").rideBoardedAt = WorldPosition(transport);
            boardStepping = false;
            return TransportStep::Done;
        }

        if (bot->GetPositionZ() < boardTarget.GetPositionZ() - 3.0f)
        {
            boardStepping = false;
        }
        else
        {
            WalkStraight(bot, boardTarget);
            return TransportStep::Walking;
        }
    }

    WorldPosition const dock = GetStopDock(transport);
    if (!IsSet(dock))
        return TransportStep::NotReady;

    Position deck;
    if (!FindDeckPoint(transport, dock.GetPositionX(), dock.GetPositionY(), dock.GetPositionZ(), deck))
        return TransportStep::NotReady;

    Position meshEnd;
    if (!FindDockEdge(bot, dock, deck, meshEnd))
        return TransportStep::NotReady;

    if (bot->GetExactDist2d(meshEnd.GetPositionX(), meshEnd.GetPositionY()) > 1.5f ||
        std::fabs(bot->GetPositionZ() - meshEnd.GetPositionZ()) > 2.0f)
    {
        bot->ClearUnitState(UNIT_STATE_IGNORE_PATHFINDING);
        bot->GetMotionMaster()->MovePoint(0, meshEnd.GetPositionX(), meshEnd.GetPositionY(), meshEnd.GetPositionZ(),
                                          FORCED_MOVEMENT_NONE, 0.0f, 0.0f, true, false);
        return TransportStep::Walking;
    }

    float const gap = bot->GetExactDist2d(deck.GetPositionX(), deck.GetPositionY());
    if (gap > TRANSPORT_STEP_ACROSS)
        return TransportStep::NotReady;

    boardTarget = deck;
    boardStepping = true;
    WalkStraight(bot, deck);
    return TransportStep::Walking;
}

MovementAction::TransportStep MovementAction::BoardLift(uint32 entry)
{
    Transport* lift = nullptr;
    float liftDist = LIFT_SEARCH_DISTANCE;
    for (Transport* transport : bot->GetMap()->GetAllTransports())
    {
        if (!transport->IsStaticTransport() || transport->GetEntry() != entry || !bot->InSamePhase(transport))
            continue;

        float const dist = bot->GetExactDist(GetLiftFloor(transport));
        if (dist < liftDist)
        {
            liftDist = dist;
            lift = transport;
        }
    }

    if (!lift)
        return TransportStep::NotReady;

    WorldPosition const liftFloor = GetLiftFloor(lift);

    if (IsStandingOnTransport(lift, bot))
    {
        lift->AddPassenger(bot, true);
        bot->StopMovingOnCurrentPos();

        if (IsSelfBot(bot))
            bot->TeleportTo(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                            bot->GetOrientation(), TELE_TO_NOT_LEAVE_TRANSPORT);

        AI_VALUE(LastMovement&, "last movement").rideBoardedAt = WorldPosition(lift);
        boardStepping = false;
        return TransportStep::Done;
    }

    float deckZ;
    bool const atLevel = GetHullHeight(lift, liftFloor.GetPositionX(), liftFloor.GetPositionY(),
                                       bot->GetPositionZ() - 1.0f, 2.0f, deckZ);
    bool const stopped = IsTransportStopped(lift);
    if (!atLevel || !stopped)
    {
        if (boardStepping)
        {
            bot->StopMovingOnCurrentPos();
            boardStepping = false;
        }

        return TransportStep::NotReady;
    }

    if (boardStepping && bot->isMoving())
        return TransportStep::Walking;

    Position const centre(liftFloor.GetPositionX(), liftFloor.GetPositionY(), deckZ + 0.1f);
    boardStepping = true;
    WalkStraight(bot, centre);
    return TransportStep::Walking;
}

MovementAction::TransportStep MovementAction::LeaveTransport(Transport* transport, WorldPosition const& landing)
{
    if (!transport || landing.GetMapId() != bot->GetMapId())
        return TransportStep::NotReady;

    if (GetLiftFloor(transport).GetExactDist2d(landing.GetPositionX(), landing.GetPositionY()) >
        TRANSPORT_BOARD_DISTANCE)
        return TransportStep::NotReady;

    auto detach = [this, transport]([[maybe_unused]] char const* why)
    {
        transport->RemovePassenger(bot, true);
        bot->StopMovingOnCurrentPos();

        if (IsSelfBot(bot))
            bot->TeleportTo(bot->GetMapId(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                            bot->GetOrientation());

        return TransportStep::Done;
    };

    bool const onDeck = IsStandingOnTransport(transport, bot);
    bool const moving = bot->isMoving();
    bool const stopped = IsTransportStopped(transport);

    if (transport->IsStaticTransport())
    {
        if (moving)
            return TransportStep::Walking;

        if (!onDeck)
            return detach("off the lift");

        if (!stopped)
            return TransportStep::NotReady;

        Position exit;
        if (!FindLiftExit(transport, landing, bot->GetPositionZ(), exit))
            return detach("no exit off the lift");

        WalkStraight(bot, exit);
        return TransportStep::Walking;
    }

    Position deck;
    Position edge;
    bool const haveDeck =
        FindDeckPoint(transport, landing.GetPositionX(), landing.GetPositionY(), landing.GetPositionZ(), deck);
    bool const haveEdge = haveDeck && FindDockEdge(bot, landing, deck, edge);
    float const toEdge = haveEdge ? bot->GetExactDist2d(edge.GetPositionX(), edge.GetPositionY()) : -1.0f;
    float const toDeck = haveDeck ? bot->GetExactDist2d(deck.GetPositionX(), deck.GetPositionY()) : -1.0f;

    float const toLanding = bot->GetExactDist2d(landing.GetPositionX(), landing.GetPositionY());
    if (!onDeck)
    {
        if (haveEdge && toEdge < 3.0f)
            return detach("reached the dock edge");

        if (toLanding < 3.0f)
            return detach("reached the landing");

        if (bot->GetPositionZ() < landing.GetPositionZ() - 3.0f)
            return detach("in the water");
    }

    if (moving)
        return TransportStep::Walking;

    if (!stopped)
        return TransportStep::NotReady;

    if (!haveEdge)
        return TransportStep::NotReady;

    if (toEdge < 1.0f)
    {
        if (onDeck && toLanding > 1.0f)
        {
            WalkStraight(bot, landing);
            return TransportStep::Walking;
        }

        return detach("at the dock edge");
    }

    if (toEdge > TRANSPORT_STEP_ACROSS && toDeck > 1.5f)
    {
        WalkStraight(bot, deck);
        return TransportStep::Walking;
    }

    WalkStraight(bot, edge);
    return TransportStep::Walking;
}

// Returns false if the bot is a real passenger of exceptTransport. AddPassenger deadlocks the map when the
// bot points to the transport but is not in its passenger set, so an old pointer is cleared manually.
bool MovementAction::ClearTransportState(Transport* exceptTransport)
{
    Transport* prior = bot->GetTransport();
    if (!prior)
        return true;

    if (prior == exceptTransport && prior->GetPassengers().count(bot))
        return false;

    prior->RemovePassenger(bot, true);
    if (bot->GetTransport())
    {
        bot->SetTransport(nullptr);
        bot->m_movementInfo.RemoveMovementFlag(MOVEMENTFLAG_ONTRANSPORT);
        bot->m_movementInfo.transport.guid.Clear();
    }

    return true;
}

void MovementAction::ClearRideState()
{
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    lastMove.lastTransportEntry = 0;
    lastMove.rideBoardedAt = WorldPosition();
    lastMove.rideSettled = false;
}

bool MovementAction::RideTransport(Transport* trans)
{
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");

    if (!IsSet(lastMove.rideBoardedAt))
        lastMove.rideBoardedAt = WorldPosition(trans);
    if (!lastMove.lastTransportEntry)
        lastMove.lastTransportEntry = trans->GetEntry();

    bool const stopped = IsTransportStopped(trans);

    bool const lift = trans->IsStaticTransport();
    WorldPosition const& boardedAt = lastMove.rideBoardedAt;
    auto const atBoardingStop = [lift, &boardedAt](float x, float y, float z)
    {
        return lift ? std::fabs(z - boardedAt.GetPositionZ()) < LIFT_STOP_HEIGHT
                    : boardedAt.GetExactDist2d(x, y) < BOARDING_STOP_RADIUS;
    };

    if (lastMove.rideSettled &&
        (!stopped || atBoardingStop(trans->GetPositionX(), trans->GetPositionY(), trans->GetPositionZ())))
        return false;

    WorldPosition const dock = stopped ? GetStopDock(trans) : WorldPosition();
    bool const haveDock = IsSet(dock);
    bool const boardingStop = haveDock && boardedAt.GetMapId() == dock.GetMapId() &&
                              atBoardingStop(dock.GetPositionX(), dock.GetPositionY(), dock.GetPositionZ());
    bool const onDeck = IsStandingOnTransport(trans, bot);
    bool const moving = bot->isMoving();

    if (!stopped || !haveDock)
        return false;

    if (boardingStop)
    {
        if (moving)
            return false;

        if (lift)
        {
            lastMove.rideSettled = true;
            return false;
        }

        Position edgeDeck;
        if (!FindDeckPoint(trans, dock.GetPositionX(), dock.GetPositionY(), dock.GetPositionZ(), edgeDeck))
            return false;

        float const toDock = trans->GetExactDist2d(dock.GetPositionX(), dock.GetPositionY());
        Position deck = edgeDeck;
        if (toDock >= 1.0f)
        {
            Position const from = onDeck ? bot->GetPosition() : edgeDeck;

            float const deckLevel = from.GetPositionZ() - 0.1f;
            float const cx = trans->GetPositionX();
            float const cy = trans->GetPositionY();
            Position walkFrom = from;
            for (uint32 draw = 0; draw < RIDE_SPOT_DRAWS; ++draw)
            {
                float const bearing = frand(-float(M_PI), float(M_PI));
                float const ux = std::cos(bearing);
                float const uy = std::sin(bearing);
                if (from.GetExactDist2d(cx, cy) < RIDE_SPOT_CENTRE_CLEAR)
                    walkFrom.Relocate(cx + ux * RIDE_SPOT_CENTRE_CLEAR, cy + uy * RIDE_SPOT_CENTRE_CLEAR,
                                      from.GetPositionZ());

                Position spot;
                float spotZ;
                char const* reject = nullptr;
                if (!FindDeckPoint(trans, cx + ux * TRANSPORT_BOARD_DISTANCE, cy + uy * TRANSPORT_BOARD_DISTANCE,
                                   deckLevel, spot, 0.0f, frand(RIDE_SPOT_MIN_DEPTH, RIDE_SPOT_MAX_DEPTH)))
                    reject = "no deck on that bearing";
                else if (!GetHullHeight(trans, spot.GetPositionX(), spot.GetPositionY(), deckLevel, 1.5f, spotZ) ||
                         std::fabs(spotZ - deckLevel) > 1.5f)
                    reject = "off the bot's level";
                else
                {
                    spot.m_positionZ = spotZ + 0.1f;
                    if (!IsDeckWalkClear(trans, walkFrom, spot))
                        reject = "hull in the way";
                }

                if (!reject)
                {
                    deck = spot;
                    break;
                }
            }
        }

        lastMove.rideSettled = true;
        if (onDeck && bot->GetExactDist2d(deck.GetPositionX(), deck.GetPositionY()) < 1.5f)
            return false;

        WalkStraight(bot, deck);
        return true;
    }

    WorldPosition const landing = lift ? GetLiftExitTarget(trans, lastMove.lastPath, bot->GetPositionZ(), dock) : dock;
    TransportStep const step = LeaveTransport(trans, landing);
    if (step == TransportStep::NotReady)
        return false;

    if (step == TransportStep::Done)
    {
        lastMove.lastCompletedTransportEntry = trans->GetEntry();
        ClearRideState();
        botAI->SetNextCheckDelay(1000);
    }

    return true;
}

// The movement pipeline with paths. It gets a TravelPath (graph or mmap), handles the
// transports, portals, and taxis on it, clips it, and dispatches the next leg.
bool MovementAction::MoveTo2(WorldPosition endPos,
                             bool idle, bool react,
                             bool ignoreEnemyTargets,
                             MovementPriority priority,
                             [[maybe_unused]] bool lessDelay, bool normalOnly)
{
    if (!endPos.IsValid())
        return false;

    UpdateMovementState();

    if (Transport* ride = bot->GetTransport(); IsTravelRide(ride))
        return botAI->CanMove() && RideTransport(ride);

    if (!IsMovingAllowed())
        return false;

    // 5. Clear the ride record if the bot left its transport.
    WaitForTransport();

    WorldPosition botPos(bot);
    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");

    // 6. Check if the bot has low activity, and check the last teleport time. With low activity, wait
    // for the teleport cooldown.
    bool const detailedMove = botAI->AllowActivity(DETAILED_MOVE_ACTIVITY);
    if (!detailedMove && lastMove.nextTeleport)
    {
        time_t const now = time(nullptr);
        if (lastMove.nextTeleport > now)
        {
            botAI->SetNextCheckDelay((uint32)((lastMove.nextTeleport - now) * IN_MILLISECONDS));
            return true;
        }
    }
    else
        lastMove.nextTeleport = 0;

    // 7. Short stop: at the destination, stop and clear the cached path.
    float const totalDistance = botPos.distance(endPos);
    if (totalDistance < sPlayerbotAIConfig.TargetPosRecalcDistance)
    {
        if (!lastMove.lastPath.empty() &&
            lastMove.lastPath.getBack().distance(endPos) <= totalDistance)
            lastMove.clear();
        bot->StopMoving();
        return false;
    }

    if (!bot->IsMounted() && !bot->IsInCombat() && bot->IsOutdoors() && bot->IsAlive() &&
        !bot->IsNonMeleeSpellCast(true) &&
        (lastMove.IsHoldActive() || getMSTimeDiff(lastMountCheckMs, getMSTime()) >= MOUNT_CHECK_INTERVAL_MS))
    {
        lastMountCheckMs = getMSTime();
        botAI->DoSpecificAction("check mount state", Event(), true);
    }

    if (IsWaitingForLastMove(priority))
        return true;

    if (!react && bot->isMoving() && !lastMove.lastPath.empty() &&
        (bot->GetTransport() ||
         lastMove.lastPath.getFront().GetMapId() == botPos.GetMapId()) &&
        lastMove.lastPath.getBack().distance(endPos) <
            std::max(totalDistance * 0.1f, sPlayerbotAIConfig.TargetPosRecalcDistance))
        return true;

    // 8. Get the travel route.
    TravelPath path = ResolveMovePath(botPos, endPos, lastMove, normalOnly);
    lastMove.setPath(path);
    if (path.empty())
        return false;

    // 9. Trim the waypoints behind the bot.
    if (!bot->GetTransport())
        path.makeShortCut(botPos, sPlayerbotAIConfig.ReactDistance, bot);
    if (path.empty())
    {
        // makeShortCut removed the full path. Bridge to the first walkable anchor on this map.
        WorldPosition anchor{};
        for (PathNodePoint const& p : lastMove.lastPath.GetPathRef())
        {
            if (p.point.GetMapId() == botPos.GetMapId() && p.isWalkable())
            {
                anchor = p.point;
                break;
            }
        }
        // The bot found an anchor. Make a path to it.
        if (IsSet(anchor))
        {
            uint32 const bridgeSteps = sPlayerbotAIConfig.TravelNodeProbeSteps
                                           ? sPlayerbotAIConfig.TravelNodeProbeSteps : 10;
            std::vector<WorldPosition> bridge = anchor.getPathFromPath({botPos}, bot, bridgeSteps);
            if (bridge.size() > 1)  // A failed probe contains only {botPos}.
                path.addPath(bridge);
        }

        if (path.empty())
        {
            LOG_DEBUG("playerbots", "[TravelFail] {} shortcut emptied path, no bridge (dist={:.0f})",
                      bot->GetName(), totalDistance);
            lastMove.setPath(path);
            return false;
        }
    }

    bool const onTransport = bot->GetTransport() != nullptr;
    if (path.UpcomingSpecialMovement(bot, sPlayerbotAIConfig.ReactDistance, onTransport))
    {
        if (HandleSpecialMovement(path))
            return true;
    }

    // 11. TRANSPORT LOGISTICS. Near a dock: if the ship is there, board it. If not, wait.

    // Transport boarding.
    PathNodePoint const* boardP = nullptr;
    for (PathNodePoint const& p : lastMove.lastPath.GetPathRef())
    {
        if (p.type == PathNodeType::NODE_TRANSPORT && p.entry &&
            p.entry != lastMove.lastCompletedTransportEntry &&
            p.point.GetMapId() == botPos.GetMapId() &&
            botPos.distance(p.point) < sPlayerbotAIConfig.ReactDistance * 2.0f)
        {
            boardP = &p;
            break;
        }
    }

    if (boardP)
    {
        GameObjectTemplate const* boardTemplate = sObjectMgr->GetGameObjectTemplate(boardP->entry);
        bool const isLift = boardTemplate && boardTemplate->type == GAMEOBJECT_TYPE_TRANSPORT;

        TransportStep step = TransportStep::NotReady;
        if (isLift)
            step = BoardLift(boardP->entry);
        else
        {
            Transport* dockShip = GetTransportForPosTolerant(
                bot->GetMap(), bot, bot->GetPhaseMask(), boardP->point.GetPositionX(), boardP->point.GetPositionY(),
                std::max(boardP->point.GetPositionZ(), bot->GetPositionZ()));
            if (dockShip && dockShip->GetEntry() == boardP->entry)
                step = BoardTransport(dockShip);
        }
        if (step == TransportStep::Done)
        {
            lastMove.lastTransportEntry = boardP->entry;
            botAI->SetNextCheckDelay(1000);
            return true;
        }

        if (step == TransportStep::Walking)
            return true;

        {
            std::vector<PathNodePoint> dry;
            for (PathNodePoint const& p : path.GetPathRef())
            {
                if (p.type == PathNodeType::NODE_TRANSPORT &&
                    (isLift || (!dry.empty() && dry.back().type == PathNodeType::NODE_TRANSPORT)))
                    break;

                WorldPosition wp = p.point;
                if (wp.isInWater())
                    break;
                dry.push_back(p);
            }

            bool const atDryEnd = dry.empty() ||
                bot->GetExactDist(dry.back().point.GetPositionX(),
                                  dry.back().point.GetPositionY(),
                                  dry.back().point.GetPositionZ()) < 5.0f;
            if (atDryEnd)
            {
                // The bot has no more dry path. Stand and wait for the ship.
                bot->StopMoving();
                botAI->SetNextCheckDelay(1000);
                return true;
            }
            path = TravelPath(dry);
        }
    }

    // A short move ignores enemies on the path, as a combat chase does.
    bool const localMove = totalDistance <= sPlayerbotAIConfig.ReactDistance;
    path.ClipPath(botAI, bot, ignoreEnemyTargets || localMove);

    // If the destination is not underwater, move the underwater waypoints to the water
    // surface. Thus the bot swims on the surface and does not dive.
    path.surfaceSnapWaypoints(endPos);

    // Telemetry: show the coordinates of the path end, the bot, and the destination. This
    // shows if the resolved path goes to the correct place.
    if (botAI->HasStrategy("debug move", BOT_STATE_NON_COMBAT))
    {
        WorldPosition tail = path.getBack();
        float const tailToDest = tail.distance(endPos);
        float const botToTail = bot->GetExactDist(tail.GetPositionX(),
                                                  tail.GetPositionY(),
                                                  tail.GetPositionZ());
        std::ostringstream tlog;
        tlog << "[PATH] tail=(" << std::fixed << std::setprecision(1)
             << tail.GetPositionX() << "," << tail.GetPositionY() << ","
             << tail.GetPositionZ()
             << ") botToTail=" << botToTail << "y tailToDest=" << tailToDest << "y";
        botAI->TellMasterNoFacing(tlog);
    }

    bool const dispatched =
        DispatchMovement(path, endPos, "walk", priority, lessDelay, react);

    if (dispatched && !idle)
        ClearIdleState();

    return dispatched;
}

// Gives the resolved path to the motion master: a spline for a multi-point path, and
// MovePoint for a single point. A bot with low activity moves by teleport.
bool MovementAction::DispatchMovement(TravelPath path, [[maybe_unused]] WorldPosition dest, char const* label,
                                      MovementPriority priority, [[maybe_unused]] bool lessDelay, bool react)
{
    // Build the PointsArray from the TravelPath.
    std::vector<WorldPosition> const& pts = path.getPointPath();
    Movement::PointsArray points;
    points.reserve(pts.size());
    for (auto const& wp : pts)
        points.emplace_back(wp.GetPositionX(), wp.GetPositionY(), wp.GetPositionZ());
    if (points.empty())
        return false;

    LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
    G3D::Vector3 const& last = points.back();

    float totalDist = 0.f;
    for (size_t i = 1; i < points.size(); ++i)
        totalDist += (points[i] - points[i - 1]).length();
    // The sum for a one-point path is zero, and then the teleport check below fails. Thus add
    // the leg from the bot to the first point. Transport-local coordinates do not come here.
    totalDist += (points.front() -
                  G3D::Vector3(bot->GetPositionX(), bot->GetPositionY(),
                               bot->GetPositionZ())).length();

    // A bot with low activity and no player near it does not walk. The walk is only visual.
    if (!botAI->AllowActivity(DETAILED_MOVE_ACTIVITY))
    {
        // The teleport target is the end of the clipped path of this tick (points.back()), not the journey destination.
        WorldPosition tail(bot->GetMapId(), last.x, last.y, last.z);
        time_t now = time(nullptr);
        if (totalDist > sPlayerbotAIConfig.ReactDistance &&
            lastMove.nextTeleport <= now &&
            !botAI->HasPlayerNearby(&tail))
        {
            float speed = std::max(bot->GetSpeed(MOVE_RUN), 0.1f);
            lastMove.nextTeleport = now + (time_t)(totalDist / speed);

            EmitDebugMove("MoveFar", "teleport",
                          tail.GetPositionX(), tail.GetPositionY(), tail.GetPositionZ());

            WorldPosition botPos(bot);
            bool const teleOk = bot->TeleportTo(bot->GetMapId(),
                                                tail.GetPositionX(), tail.GetPositionY(),
                                                tail.GetPositionZ(),
                                                botPos.getAngleTo(tail));

            LOG_DEBUG("playerbots",
                      "low-activity teleport bot={} ok={} "
                      "from={:.1f},{:.1f},{:.1f} to={:.1f},{:.1f},{:.1f} map {} "
                      "dist={:.0f} cooldown={}s",
                      bot->GetName(), teleOk,
                      botPos.GetPositionX(), botPos.GetPositionY(), botPos.GetPositionZ(),
                      tail.GetPositionX(), tail.GetPositionY(), tail.GetPositionZ(),
                      botPos.GetMapId(), totalDist, (int64)(lastMove.nextTeleport - now));
            if (sPlayerbotAIConfig.HasLog("bot_movement.csv"))
            {
                std::ostringstream out;
                out << sPlayerbotAIConfig.GetTimestampStr() << "," << bot->GetName() << ","
                    << botPos.GetMapId() << ","
                    << botPos.GetPositionX() << "," << botPos.GetPositionY() << "," << botPos.GetPositionZ() << ","
                    << tail.GetPositionX() << "," << tail.GetPositionY() << "," << tail.GetPositionZ() << ","
                    << totalDist << "," << static_cast<int>(priority) << "," << (react ? 1 : 0)
                    << ",1,teleport," << label;
                sPlayerbotAIConfig.Log("bot_movement.csv", out.str().c_str());
            }
            return teleOk;
        }
    }

    // AC ForcedMovement has no FLIGHT value. The speed and the flight flags below control flight.
    ForcedMovement moveMode = FORCED_MOVEMENT_RUN;
    if (Player* master = botAI->GetMaster())
    {
        if (bot->IsFriendlyTo(master) && master->IsWalking() &&
            bot->GetExactDist2d(master) < 5.0f)
        {
            moveMode = FORCED_MOVEMENT_WALK;
        }
    }

    bool const generatePath = !bot->IsFlying() && !bot->isSwimming() &&
                              !bot->IsInWater() && !bot->IsUnderWater();

    bot->ClearEmoteState();
    if (!bot->IsStandState())
        bot->SetStandState(UNIT_STAND_STATE_STAND);

    // mm.Clear makes sure that there is exactly one generator.
    MotionMaster* mm = bot->GetMotionMaster();
    mm->Clear();

    if (points.size() >= 2)
        mm->MoveSplinePath(&points, moveMode);
    else
    {
        float const flySpeed = bot->IsFlying() ? bot->GetSpeed(MOVE_FLIGHT) : 0.0f;
        mm->MovePoint(0, last.x, last.y, last.z, moveMode,
                      flySpeed, 0.0f, generatePath, false);
    }

    EmitDebugMove("MoveFar", label, last.x, last.y, last.z);

    // Record the dispatched target and priority in lastMove. The duplicate check and the
    // priority replacement check of MoveTo read these values.
    lastMove.Set(bot->GetMapId(), last.x, last.y, last.z,
                 bot->GetOrientation(), priority);

    if (sPlayerbotAIConfig.HasLog("bot_movement.csv"))
    {
        std::ostringstream out;
        out << sPlayerbotAIConfig.GetTimestampStr() << "," << bot->GetName() << ","
            << bot->GetMapId() << ","
            << bot->GetPositionX() << "," << bot->GetPositionY() << "," << bot->GetPositionZ() << ","
            << last.x << "," << last.y << "," << last.z << ","
            << totalDist << "," << static_cast<int>(priority) << "," << (react ? 1 : 0) << ","
            << points.size() << "," << (points.size() >= 2 ? "spline" : "point") << "," << label;
        sPlayerbotAIConfig.Log("bot_movement.csv", out.str().c_str());
    }

    return true;
}
