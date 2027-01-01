/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 *
 * Movement funnel declarations (MoveTo2, ResolveMovePath, DispatchMovement, WaitForTransport,
 * HandleSpecialMovement, FollowOnTransport) ported from the CMaNGOS playerbots project
 * (https://github.com/cmangos/playerbots), GPL v2, with modifications for AzerothCore.
 * Original authors:
 *   Sebastiaan Keek (mostlikely4r) <sebastiaan.keek@gmail.com>
 *   celguar <celguar@gmail.com>
 *   David Parra Ausina (davidonete/Flekz) <davidparraausina@gmail.com>
 */

#ifndef PLAYERBOTS_MOVEMENTACTIONS_H
#define PLAYERBOTS_MOVEMENTACTIONS_H

#include "Action.h"
#include "LastMovementValue.h"
#include "PathGenerator.h"
#include "PlayerbotAIConfig.h"
#include <chrono>
#include <cmath>
#include <vector>

class Player;
class PlayerbotAI;
class Unit;
class WorldObject;

struct Position;

// ============================================================================
// MOVEMENT DESIGN INTENT
//
// The goal is bot movement that looks natural, responds fast, and has a low server cost. The design must scale to
// thousands of bots. Teleports and skipped travel are kept to a minimum. Each one writes a debug log that shows
// where the movement needs improvement.
//
// The pipeline is a port of the cmangos playerbot movement code (MoveTo / MoveTo2 / DispatchMovement /
// ResolveMovePath).
//
// --- MoveTo ----------------------------------------------------
//  1. CAN THE BOT MOVE?  UpdateMovementState and IsMovingAllowed stop a bot that is dead, under crowd control,
//     in flight, or not in control.
//  2. WHICH UNIT MOVES?  A bot in a vehicle seat with control moves the vehicle base. A passenger without control
//     does not move.
//  3. IS THE MOVE PERMITTED NOW?  MovementPriority controls replacement. While the bot walks, an action with a
//     lower priority does not replace the walk. An action with a higher or equal priority replaces it (the newest
//     wins). Then the duplicate check stops a repeat of the same move.
//  4. EXACT OR ROUTED?  Some moves must go exactly as given: exact waypoints (formations), units that fly or swim,
//     backward steps, vehicles (the route planner has no data for a mover that is not a bot), and the
//     disableMoveSplinePath config. These moves go directly to a point dispatch (DoMovePoint) and do not enter
//     MoveTo2. All other moves go through the routing pipeline.
//
// --- MoveTo2: the routing pipeline ------------------------------------------
//  5. RIDE RECORD.  (WaitForTransport) If the bot is not on its recorded transport, clear the record.
//     RideTransport, before this step, controls a bot that is on its ride.
//  6. TRAVEL SKIP.  A bot with low activity and no player near it moves by teleport, not by a walk. This
//     decreases the server cost. This stage waits for the teleport cooldown. DispatchMovement does the teleport.
//  7. AT THE DESTINATION?  (short stop, TargetPosRecalcDistance) When the bot is nearer than the threshold, the
//     journey ends. The bot stops, and the cached path is cleared.
//     Then, out of combat, a bot that is not mounted runs the mount check, at most every 2 seconds. While a
//     mount cast holds the movement, MoveTo2 stops here.
//  8. GET A ROUTE.  (ResolveMovePath)
//       - Use the cached path again while the destination moved only a small distance (less than 10% of the
//         journey). This prevents a new plan at each tick.
//       - Near and on the same map (in SightDistance): use a direct navmesh query.
//       - Far or on a different map: the travel node graph (roads, boats, flights, portals) plans the trip leg by
//         leg. The server builds the graph at start. The graph does not change at runtime, because the map threads
//         read it at the same time, and a change is a data race. If the graph has no route on the map, probe
//         toward the goal in limited steps. Stop at the first probe that gives no progress, and write a log.
//       - Regression guard: if a new plan ends farther from the goal than the cached plan, keep the cached plan.
//       - Last fallback: a single point at the destination. Thus the bot always tries a move, and a failure shows
//         as "no progress", not as no action. A normal_only move and a move to a different map get no fallback.
//         Then MoveTo2 returns false.
//     ResolveMovePath only plans. It does not dispatch a move.
//  9. TRIM THE PATH.  (makeShortCut) Remove the waypoints that the bot can walk to in a straight line. If the trim
//     removed the full path, make a bridge to the nearest anchor on the path that the bot can reach.
// 10. SPECIAL FIRST LEG?  (UpcomingSpecialMovement / HandleSpecialMovement) When the next path element is not
//     plain ground, the bot must do an interaction, not a walk: use the portal, go into the area trigger, board or
//     leave the transport, or talk to the flight master and take the taxi. Each handler changes one special leg
//     into game actions. Then the pipeline continues on the other side. UpcomingSpecialMovement runs first and cuts
//     the path, so that the head is the special leg. HandleSpecialMovement looks only at the head. Thus always call
//     the two functions together.
// 11. TRANSPORT LOGISTICS.  Near a dock: if the ship is there, board it. If not, walk to the edge of the water and
//     hold.
// 12. DANGER ON THE PATH.  (ClipPath) Stop the walk before hostile camps, unless the caller accepts the risk or the
//     move is short. It is better to stop than to pull enemies that the bot did not select.
// 13. WATER SURFACE.  (surfaceSnapWaypoints) When the destination is not underwater, the waypoints under the water
//     move up to the surface. Thus a bot swims on the surface, not along the floor.
// 14. DISPATCH.  (DispatchMovement) This is the only place where legs move. Each dispatch makes one motion
//     generator (a multi-point spline, or a single-point fallback). The target and the priority are recorded for
//     the duplicate and replacement checks. A bot with no player near it can move by teleport (with a log).
//     DispatchMovement does not set an AI delay.
//
// --- The rules the pipeline enforces ----------------------------------------
//
// REPLACEMENT (stage 3). MovementPriority controls movement replacement. While a walk is in progress, a request
// with a lower priority does not replace it. A request with a higher or equal priority replaces it (the newest
// wins). A position hold (SetNextMovementDelay) is strict: only a higher priority stops it. Thus a FORCED
// encounter hold is absolute. A NORMAL hold (an RPG pause) blocks the walks of the bot, but combat movement stops
// it. A hold applies only to movement. The AI stays active and continues to fight.
//
// ALWAYS ACTIVE. A walk does not put the AI to sleep. An early return in the action ignores repeated calls and
// calls with a lower priority. If the bot still moves to a destination that did not change much, the action does
// nothing. Combat callers keep react=false. The early return checks again when the target moves.
//
// CROSS-TRANSPORT FOLLOW. A follow onto a different deck is not a walk. No navmesh connects two transports that
// move independently. The bot and the target can be on different transports (or only one is on a transport) and
// in sight. Then the bot leaves its transport, moves to the target, and boards the transport of the target. All of
// this occurs in one tick, before the follow of the engine.
//
// MOVENEAR SEMANTICS. MoveNear(WorldObject*, dist) means contact range. The function limits dist to
// GetRange("follow"). Thus "near an object" is always a short distance, whatever the caller gives. A caller that
// needs a real distance (spread mechanics: "stand 22y from the marked player") must use the coordinate overload
// MoveNear(mapId, x, y, z, dist). That overload applies the raw offset. Each function has one meaning, so the
// behavior does not depend on a limit that the caller cannot see.
// ============================================================================

#define ANGLE_45_DEG (static_cast<float>(M_PI) / 4.f)
#define ANGLE_90_DEG M_PI_2
#define ANGLE_120_DEG (2.f * static_cast<float>(M_PI) / 3.f)

// The default path types that GeneratePath accepts.
constexpr uint32 DEFAULT_PATH_ACCEPT_MASK = PATHFIND_NORMAL | PATHFIND_INCOMPLETE;

struct PathResult
{
    Movement::PointsArray points;
    bool reachable;
};

// Why a move command did or did not reach the MotionMaster. Duplicate and Waiting are normal while a
// bot walks to a destination its action re-offers every tick, so neither one is a refusal.
enum class MoveOutcome : uint8
{
    Issued,
    Duplicate,
    Waiting,
    NotAllowed,
    NoPath,
    // MoveTo returns false here and callers branch on it, so kept apart from Issued
    AlreadyThere,
};

class MovementAction : public Action
{
public:
    MovementAction(PlayerbotAI* botAI, std::string const name);

protected:
    // Only with the "debug move" non-combat strategy. Subclasses can override it to add context.
    virtual void EmitDebugMove(char const* method, char const* generator, float x, float y, float z,
                               char const* extra = nullptr);

    // speedXY and speedZ default to run speed. The jump lasts its length over speedXY, and MoveJump
    // drops one at a speedXY of 0.1 or less.
    bool JumpTo(uint32 mapId, float x, float y, float z, MovementPriority priority = MovementPriority::MOVEMENT_NORMAL,
                float speedXY = 0.0f, float speedZ = 0.0f);
    bool MoveNear(uint32 mapId, float x, float y, float z, float distance = sPlayerbotAIConfig.ContactDistance,
                  MovementPriority priority = MovementPriority::MOVEMENT_NORMAL);
    bool MoveToLOS(WorldObject* target, bool ranged = false);
    // Stages 1-4 of the funnel above. `react=true` skips the early return of the "always active" rule.
    bool MoveTo(uint32 mapId, float x, float y, float z, bool idle = false, bool react = false,
                bool normal_only = false, bool exact_waypoint = false,
                MovementPriority priority = MovementPriority::MOVEMENT_NORMAL, bool lessDelay = false,
                bool backwards = false, bool ignoreEnemyTargets = false);
    // MoveTo with the reason a move didn't take. Code can then try another destination on NoPath, but
    // not while the bot is still walking to the last one. Pass normal_only to get NoPath: without it, a
    // bot with no path walks straight at the point.
    MoveOutcome TryMoveTo(uint32 mapId, float x, float y, float z, bool idle = false, bool react = false,
                          bool normal_only = false, bool exact_waypoint = false,
                          MovementPriority priority = MovementPriority::MOVEMENT_NORMAL, bool lessDelay = false,
                          bool backwards = false, bool ignoreEnemyTargets = false);

    // Submits already-validated path points through the funnel checks and preserves them in the spline.
    bool MoveToValidatedPath(Movement::PointsArray const& path,
                             MovementPriority priority = MovementPriority::MOVEMENT_NORMAL);

    bool MoveTo2(WorldPosition endPos,
                 bool idle = false, bool react = false,
                 bool ignoreEnemyTargets = false,
                 MovementPriority priority = MovementPriority::MOVEMENT_NORMAL,
                 bool lessDelay = false,
                 bool normalOnly = false);

    // Stage 14: the central dispatch for walks.
    bool DispatchMovement(TravelPath path,
                          WorldPosition dest,
                          char const* label,
                          MovementPriority priority = MovementPriority::MOVEMENT_NORMAL,
                          bool lessDelay = false,
                          bool react = false);
    bool MoveTo(WorldObject* target, float distance = 0.0f,
                MovementPriority priority = MovementPriority::MOVEMENT_NORMAL);
    bool MoveNear(WorldObject* target, float distance = sPlayerbotAIConfig.ContactDistance,
                  MovementPriority priority = MovementPriority::MOVEMENT_NORMAL);
    float GetFollowAngle();
    bool Follow(Unit* target, float distance = sPlayerbotAIConfig.FollowDistance);
    bool Follow(Unit* target, float distance, float angle);
    // Cross-transport follow (see the rule above). Returns true if the bot changed transport in this
    // tick. Then the caller must skip the follow of the engine for this tick.
    bool FollowOnTransport(Unit* target);
    bool ReachCombatTo(Unit* target, float distance = 0.0f);
    void SetNextMovementDelay(float delayMillis,
                              MovementPriority priority = MovementPriority::MOVEMENT_FORCED);
    bool IsMovingAllowed(WorldObject* target);
    bool IsDuplicateMove(float x, float y, float z);
    bool IsMovingAllowed();
    bool CanOverrideMovement(MovementPriority priority);
    bool IsMoveAccepted(float x, float y, float z, MovementPriority priority);
    bool IsWaitingForLastMove(MovementPriority priority);
    bool IsHoldingAtDockWait() const;
    bool Flee(Unit* target);
    void ClearIdleState();
    void UpdateMovementState();
    enum class RetreatPolicy
    {
        Default,
        RejectDrops
    };

    bool MoveAway(Unit* target, float distance = sPlayerbotAIConfig.FleeDistance, bool backwards = false,
                  RetreatPolicy policy = RetreatPolicy::Default);
    bool MoveFromGroup(float distance);
    bool Move(float angle, float distance);
    bool GetRandomPointInCone(Position const& origin, float orientation, float halfArc, float minDistance,
                              float maxDistance, Position& out, float maxBelow = 3.0f, float maxAbove = 3.0f,
                              uint8 attempts = 8);
    bool MoveInside(uint32 mapId, float x, float y, float z, float distance = sPlayerbotAIConfig.FollowDistance,
                    MovementPriority priority = MovementPriority::MOVEMENT_NORMAL);
    void CreateWp(Player* wpOwner, float x, float y, float z, float o, uint32 entry, bool important = false);
    Position BestPositionForMeleeToFlee(Position pos, float radius);
    Position BestPositionForRangedToFlee(Position pos, float radius);
    bool FleePosition(Position pos, float radius, uint32 minInterval = 1000);
    bool StepOutOfArea(Position const& centre, float radius, std::vector<Position> const& otherAreas = {},
                       uint32 minInterval = 1000);
    void RecordFlee(Position const& pos, float radius, float angle);
    bool CheckLastFlee(float curAngle, std::list<FleeInfo>& infoList);

    PathResult GeneratePath(float x, float y, float z, uint32 acceptMask = DEFAULT_PATH_ACCEPT_MASK,
                            bool forceDestination = false);

    // Stage 8. The only value it writes is lastCompletedTransportEntry, which it clears for a new path.
    TravelPath ResolveMovePath(WorldPosition startPos,
                               WorldPosition endPos,
                               LastMovement& lastMove,
                               bool normalOnly = false);

    // Stage 10. Call TravelPath::UpcomingSpecialMovement first. Returns false while the bot must still
    // walk, for example into the radius of an area trigger.
    bool HandleSpecialMovement(TravelPath& path);

    void WaitForTransport();

    // Transport boarding helpers. FollowAction and the travel plan use them.
    static Transport* GetTransportForPosTolerant(Map* map, WorldObject* ref,
        uint32 phaseMask, float x, float y, float z);
    static bool IsStandingOnTransport(Transport* transport, Unit* unit);
    static WorldPosition GetLiftFloor(Transport* lift);
    static bool FindBoardingPointOnTransport(Map* map, Transport* transport,
        WorldObject* ref, float refX, float refY, float refZ,
        float botX, float botY, float botZ,
        float& outX, float& outY, float& outZ);
    enum class TransportStep
    {
        NotReady,
        Walking,
        Done
    };
    TransportStep BoardTransport(Transport* transport);
    TransportStep BoardLift(uint32 entry);
    TransportStep LeaveTransport(Transport* transport, WorldPosition const& landing);
    bool RideTransport(Transport* transport);
    bool IsTravelRide(Transport* transport);
    bool ClearTransportState(Transport* exceptTransport);
    void ClearRideState();

protected:
    struct CheckAngle
    {
        float angle;
        bool strict;
    };

    void LogMoveSpline(char const* kind, Unit* target);
    bool HasGroundPath(char const* kind, float x, float y, float z);
    bool IsTransportStopped(Transport* transport);
    WorldPosition GetStopDock(Transport* transport);

private:
    bool wasMovementRestricted = false;
    // The spline id of the last move that LogMoveSpline wrote to bot_movement.csv.
    uint32 lastLoggedMoveSpline = 0;
    uint32 lastMountCheckMs = 0;
    void DoMovePoint(Unit* unit, float x, float y, float z, bool generatePath, bool backwards);

    ObjectGuid dockingTransport;
    Position dockingPos;
    uint32 dockingSinceMs = 0;

    WorldPosition stopDock;
    uint32 stopDockSinceMs = 0;
    Position boardTarget;
    bool boardStepping = false;
};

class FleeAction : public MovementAction
{
public:
    FleeAction(PlayerbotAI* botAI) : MovementAction(botAI, "flee")
    {
    }

    bool Execute(Event event) override;
    bool isUseful() override;
};

class FleeWithPetAction : public MovementAction
{
public:
    FleeWithPetAction(PlayerbotAI* botAI) : MovementAction(botAI, "flee with pet") {}

    bool Execute(Event event) override;
};

class AvoidAoeAction : public MovementAction
{
public:
    AvoidAoeAction(PlayerbotAI* botAI, uint32 moveInterval = 1000)
        : MovementAction(botAI, "avoid aoe"), MoveInterval(moveInterval)
    {
    }

    bool isUseful() override;
    bool Execute(Event event) override;

protected:
    bool AvoidAuraWithDynamicObj();
    bool AvoidGameObjectWithDamage();
    bool AvoidUnitWithDamageAura();
    time_t lastTellTimer = 0;
    bool HasLastMove = false;
    std::chrono::steady_clock::time_point LastMoveTime;
    uint32 MoveInterval;
};

class CombatFormationMoveAction : public MovementAction
{
public:
    CombatFormationMoveAction(PlayerbotAI* botAI, std::string name = "combat formation move",
                              uint32 moveInterval = 1000)
        : MovementAction(botAI, name), MoveInterval(moveInterval)
    {
    }

    bool isUseful() override;
    bool Execute(Event event) override;

protected:
    Position AverageGroupPos(float dis = sPlayerbotAIConfig.SightDistance, bool ranged = false, bool self = false);
    Player* NearestGroupMember(float dis = sPlayerbotAIConfig.SightDistance);
    float AverageGroupAngle(Unit* from, bool ranged = false, bool self = false);
    Position GetNearestPosition(std::vector<Position> const& positions);
    float GetTurnDistance(Unit* target);
    bool MoveRoundTarget(Unit* target, float angle1, float angle2);
    bool HasLastMove = false;
    std::chrono::steady_clock::time_point LastMoveTime;
    uint32 MoveInterval;
};

class TankFaceAction : public CombatFormationMoveAction
{
public:
    TankFaceAction(PlayerbotAI* botAI) : CombatFormationMoveAction(botAI, "tank face") {}

    bool Execute(Event event) override;
};

class RearFlankAction : public MovementAction
{
    // 90 degree minimum angle prevents any frontal cleaves/breaths and avoids parry-hasting the current target.
    // 120 degree maximum angle leaves a 120 degree symmetrical cone at the tail end which is usually enough to avoid
    // tail swipes. Some dragons or mobs may have different danger zone angles, override if needed.
public:
    RearFlankAction(PlayerbotAI* botAI, float distance = 0.0f, float minAngle = ANGLE_90_DEG,
                    float maxAngle = ANGLE_120_DEG, std::string const& name = "rear flank")
        : MovementAction(botAI, name)
    {
        this->distance = distance;
        this->minAngle = minAngle;
        this->maxAngle = maxAngle;
    }

    std::string const GetTargetName() override { return "current target"; };
    bool Execute(Event event) override;
    bool isUseful() override;

protected:
    float distance, minAngle, maxAngle;
};

class BossRearFlankAction : public RearFlankAction
{
public:
    BossRearFlankAction(PlayerbotAI* botAI, std::string bossName, float distance = 0.0f, float minAngle = ANGLE_90_DEG,
                        float maxAngle = ANGLE_120_DEG)
        : RearFlankAction(botAI, distance, minAngle, maxAngle, bossName + " rear flank"),
          bossName(std::move(bossName)) {}

    Unit* GetTarget() override;

protected:
    const std::string bossName;
};

class DisperseSetAction : public Action
{
public:
    DisperseSetAction(PlayerbotAI* botAI, std::string const name = "disperse set") : Action(botAI, name) {}

    bool Execute(Event event) override;
    float DEFAULT_DISPERSE_DISTANCE_RANGED = 5.0f;
    float DEFAULT_DISPERSE_DISTANCE_MELEE = 2.0f;
};

class RunAwayAction : public MovementAction
{
public:
    RunAwayAction(PlayerbotAI* botAI) : MovementAction(botAI, "runaway") {}

    bool Execute(Event event) override;
};

class MoveToLootAction : public MovementAction
{
public:
    MoveToLootAction(PlayerbotAI* botAI) : MovementAction(botAI, "move to loot") {}

    bool Execute(Event event) override;

private:
    // Progress watchdog: stop chasing a loot target we are not actually getting closer to.
    ObjectGuid lootWatchGuid;
    float lootWatchDistance = -1.0f;
    uint32 lootWatchMs = 0;
    uint32 lootWatchLastEvalMs = 0;
};

class MoveOutOfEnemyContactAction : public MovementAction
{
public:
    MoveOutOfEnemyContactAction(PlayerbotAI* botAI) : MovementAction(botAI, "move out of enemy contact") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class SetFacingTargetAction : public Action
{
public:
    SetFacingTargetAction(PlayerbotAI* botAI) : Action(botAI, "set facing") {}

    bool Execute(Event event) override;
    bool isUseful() override;
    bool isPossible() override;
};

class SetBehindTargetAction : public CombatFormationMoveAction
{
public:
    SetBehindTargetAction(PlayerbotAI* botAI) : CombatFormationMoveAction(botAI, "set behind") {}

    bool Execute(Event event) override;
};

class MoveOutOfCollisionAction : public MovementAction
{
public:
    MoveOutOfCollisionAction(PlayerbotAI* botAI) : MovementAction(botAI, "move out of collision") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MoveOutOfDarkWaterAction : public MovementAction
{
public:
    MoveOutOfDarkWaterAction(PlayerbotAI* botAI) : MovementAction(botAI, "move out of dark water") {}

    bool Execute(Event event) override;
    bool isUseful() override;
    bool IsSurvivalAction() const override { return true; }
};

class RelocateOutOfDarkWaterAction : public MovementAction
{
public:
    RelocateOutOfDarkWaterAction(PlayerbotAI* botAI) : MovementAction(botAI, "relocate out of dark water") {}

    bool Execute(Event event) override;
    bool isUseful() override;
    bool IsSurvivalAction() const override { return true; }
};

class MoveRandomAction : public MovementAction
{
public:
    MoveRandomAction(PlayerbotAI* botAI) : MovementAction(botAI, "move random") {}

    bool Execute(Event event) override;
    bool isUseful() override;
};

class MoveInsideAction : public MovementAction
{
public:
    MoveInsideAction(PlayerbotAI* botAI, float x, float y, float distance = 5.0f) : MovementAction(botAI, "move inside")
    {
        this->x = x;
        this->y = y;
        this->distance = distance;
    }
    virtual bool Execute(Event event);

protected:
    float x, y, distance;
};

class RotateAroundTheCenterPointAction : public MovementAction
{
public:
    RotateAroundTheCenterPointAction(PlayerbotAI* botAI, std::string name, float center_x, float center_y,
                                     float radius = 40.0f, uint32 intervals = 16, bool clockwise = true,
                                     float start_angle = 0)
        : MovementAction(botAI, name)
    {
        this->center_x = center_x;
        this->center_y = center_y;
        this->radius = radius;
        this->intervals = intervals;
        this->clockwise = clockwise;
        this->call_counters = 0;
        for (uint32 i = 0; i < intervals; i++)
        {
            float angle = start_angle + 2 * M_PI * i / intervals;
            waypoints.push_back(std::make_pair(center_x + cos(angle) * radius, center_y + sin(angle) * radius));
        }
    }
    virtual bool Execute(Event event);

protected:
    virtual uint32 GetCurrWaypoint() { return 0; }
    uint32 FindNearestWaypoint();
    float center_x, center_y, radius;
    uint32 intervals, call_counters;
    bool clockwise;
    std::vector<std::pair<float, float>> waypoints;
};

class MoveFromGroupAction : public MovementAction
{
public:
    MoveFromGroupAction(PlayerbotAI* botAI, std::string const name = "move from group") : MovementAction(botAI, name) {}

    bool Execute(Event event) override;
};

class MoveAwayFromCreatureAction : public MovementAction
{
public:
    MoveAwayFromCreatureAction(PlayerbotAI* botAI, std::string name, uint32 creatureId, float range, bool alive = true)
        : MovementAction(botAI, name), creatureId(creatureId), range(range), alive(alive)
    {
    }

    bool Execute(Event event) override;
    bool isPossible() override;

private:
    uint32 creatureId;
    float range;
    bool alive;
};

class MoveAwayFromPlayerWithDebuffAction : public MovementAction
{
public:
    MoveAwayFromPlayerWithDebuffAction(PlayerbotAI* botAI, std::string name, uint32 spellId, float range)
        : MovementAction(botAI, name), spellId(spellId), range(range)
    {
    }

    bool Execute(Event event) override;
    bool isPossible() override;

private:
    uint32 spellId;
    float range;
};

#endif
