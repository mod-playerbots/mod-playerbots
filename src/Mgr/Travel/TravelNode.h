/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 *
 * TravelPath execution and node generation declarations ported from the CMaNGOS playerbots project
 * (https://github.com/cmangos/playerbots), GPL v2, with modifications for AzerothCore.
 * Original authors:
 *   Sebastiaan Keek (mostlikely4r) <sebastiaan.keek@gmail.com>
 *   Cyberium <cyberium@users.noreply.github.com>
 */

#ifndef PLAYERBOTS_TRAVELNODE_H
#define PLAYERBOTS_TRAVELNODE_H

#include "TravelMgr.h"
#include <shared_mutex>

struct AreaTrigger;

// THEORY
//
//  Pathfinding uses the detour recast navmesh engine for the movement of mobs, NPCs, and bots.
//  Because mobs and npc movement is based on following a player or a set path the PathGenerator is limited to 296y.
//  This means that when trying to find a path from A to B distances beyond 296y will be a best guess often moving in a
//  straight path. Bots would get stuck moving from Northshire to Stormwind because there is no 296y path that doesn't
//  go (initially) the wrong direction.
//
//  To remedy this limitation without altering the PathGenerator limits too much this node system was introduced.
//
//   <S> ---> [N1] ---> [N2] ---> [N3] ---> <E>
//
//  Bot at <S> wants to move to <E>
//  [N1],[N2],[N3] are predefined nodes. A bot can move from [N1] to [N2] and from [N2] to [N3], but not from [N1] to
//  [N3]. If the bot can move from [S] to [N1] and from [N3] to [E], the bot has a complete route.
//
//  Terminology:
//  Node:  A location on a map that bots often travel to, or must travel through to get to other nodes. The DB table
//         `playerbots_travelnode` stores the nodes.
//  Link:  The connection between two nodes. A link shows that the bot can travel from one node to the other node.
//         A link has one direction. The table `playerbots_travelnode_link` stores the links.
//  Path:  The waypoint path that the standard PathGenerator returns for a move from one node (or position) to another.
//         A path can be incomplete or empty. Then there is no link. The table `playerbots_travelnode_path` stores the
//         paths.
//  Route: The list of nodes that gives the shortest route from a node to a distant node. A standard A* search on the
//         links calculates the routes.
//
//  Edge types (TravelNodePathType):
//    walk(1)          - A walk along navmesh waypoints (stored in the DB)
//    areaTrigger(2)   - An AreaTrigger teleport (found automatically at startup)
//    transport(3)     - A boat or zeppelin (found automatically from MO_TRANSPORT)
//    flightPath(4)    - A taxi flight between flight masters
//    5                - Not used. It is reserved for teleportSpell (spell teleports, for example mage portals).
//    staticPortal(6)  - A one-way teleport link from a spellcaster portal GO to its destination (the prune passes
//                       do not remove it)
//
//  At server start, TravelNodeMap::Init() loads the saved nodes and links. Init() calculates the undirected connected
//  components for O(1) reachability checks (see PrecomputeReachability), and builds a taxi BFS graph. The generation
//  calculates the paths and routes one time and saves them. Bots do not build paths or add nodes at runtime. The map
//  threads share the graph, and a change needs a unique_lock that stops them (100-250ms spikes). Only the startup and
//  the `.playerbots travel generatenode` console command add nodes.
//
//  Initially the current nodes have been made:
//  Flightmasters and Inns (Bots can use these to fast-travel so eventually they will be included in the route
//  calculation) WorldBosses and Unique bosses in instances (These are logical places bots might want to go in
//  instances) Player start spawns (Obviously all lvl1 bots will spawn and move from here) Area triggers locations with
//  teleport and their teleport destinations (These used to travel in or between maps) Transports including elevators
//  (Again used to travel in and in maps) (sub)Zone means (These are the center most point for each sub-zone which is
//  good for global coverage).
//
//  For more coverage and links, make extra nodes manually with the ".playerbots travel generatenode" console command
//  after you import the specified node. The current implementation puts nodes on paths (also complete paths) at
//  sub-zone transitions or at random positions. After the calculation of the possible links, the generation removes
//  a node if it does not give local coverage.
//
//  Travel Flow:
//
//  GetFullPath selects the nearest candidate nodes on each map and runs A* to get a node route. Then BuildPath makes
//  a flat TravelPath with typed waypoints (walk, portal, transport, flight). MoveTo2 uses the cached TravelPath again
//  while the destination does not change. When the head segment is special, UpcomingSpecialMovement cuts the path to
//  it. HandleSpecialMovement then dispatches the related action (portal interaction, area trigger, transport board,
//  taxi flight). The portal and transport edges in the A* graph give the travel between maps.
//
//  If the planner finds no route, a move on the same map goes in a straight line to the destination. A move to a
//  different map stops.
//
//  The routing does not use hearthstones and mage teleports. They need route changes for each bot under a lock.
//  Mage portals can be added in a later version.
//
//  Thread Safety:
//
//  The world thread builds the graph one time at startup (LoadNodeStore and the generation in Init()). The bot AI does
//  not change it after that. For a missing or incomplete segment on the same map, the bot moves to the node point
//  (see TravelNodeRoute::BuildPath). A bot map thread does not build the segment.
//
//  GetFullPath gets m_nMapMtx with try_lock_shared before it reads the graph. When an edit holds the lock, it returns
//  an empty path. Thus the resolve fails, and the map thread of the bot does not wait. saveNodeStore() does not get a
//  lock. It only reads the graph to save it.
//
//  Only GM commands can change the graph at runtime (DebugAction.cpp 'load node' / 'crop path', console 'travel
//  generatenode'). Each command holds a unique_lock on m_nMapMtx for the full edit.
//

enum class TravelNodePathType : uint8
{
    none = 0,
    walk = 1,
    areaTrigger = 2,
    transport = 3,
    flightPath = 4,
    // teleportSpell = 5 // Reserved. Not used.
    staticPortal = 6
};

struct LinkProbeResult
{
    std::vector<WorldPosition> path;
    PathProbeInfo probe;
    size_t forwardSize = 0;
    WorldPosition forwardEnd;
    bool reached = false;
    bool bridged = false;
    bool accepted = false;
    std::string cheatReason;
};

// A connection between two nodes.
class TravelNodePath
{
public:
    // Constructor
    TravelNodePath(float distance = 0.1f, float extraCost = 0,
                   uint8 pathType = (uint8)TravelNodePathType::walk,
                   uint32 pathObject = 0, bool calculated = false,
                   std::vector<uint8> maxLevelCreature = {0, 0, 0},
                   float swimDistance = 0)
        : extraCost(extraCost),
          calculated(calculated),
          distance(distance),
          maxLevelCreature(maxLevelCreature),
          swimDistance(swimDistance),
          pathType(TravelNodePathType(pathType)),
          pathObject(pathObject)  // reorder args - whipowill
    {
        if (pathType != (uint8)TravelNodePathType::walk)
            complete = true;
    }

    TravelNodePath(TravelNodePath* basePath)
    {
        complete = basePath->complete;
        path = basePath->path;
        extraCost = basePath->extraCost;
        calculated = basePath->calculated;
        distance = basePath->distance;
        maxLevelCreature = basePath->maxLevelCreature;
        swimDistance = basePath->swimDistance;
        pathType = basePath->pathType;
        pathObject = basePath->pathObject;
    }

    // Getters
    bool getComplete() { return complete || pathType != TravelNodePathType::walk; }
    std::vector<WorldPosition> const& GetPath() const { return path; }

    TravelNodePathType getPathType() { return pathType; }
    uint32 getPathObject() { return pathObject; }

    float getDistance() { return distance; }
    float getSwimDistance() { return swimDistance; }
    float getExtraCost() { return extraCost; }
    std::vector<uint8> getMaxLevelCreature() { return maxLevelCreature; }

    void setCalculated(bool calculated1 = true) { calculated = calculated1; }

    bool getCalculated() { return calculated; }

    // A temporary marker that is not saved to the DB. BuildPath sets it to true when it builds this
    // path in the current generation run. Thus the cheating-link sweep changes only new links, and not
    // the curated links from the DB. The default is false. Paths from the DB keep false, because the
    // DB does not store the marker.
    void setBuiltDuringRun(bool built = true) { builtDuringRun = built; }
    bool getBuiltDuringRun() { return builtDuringRun; }

    std::string const print();

    // Setters
    void setComplete(bool complete1) { complete = complete1; }

    void setPath(std::vector<WorldPosition> path1) { path = std::move(path1); }

    bool SetTransportRideCost(uint32 entry);

    void setPathType(TravelNodePathType pathType1) { pathType = pathType1; }

    void setPathObject(uint32 pathObject1) { pathObject = pathObject1; }

    void calculateCost(bool distanceOnly = false);

    float getCost(Player* bot = nullptr, uint32 cGold = 0);
    uint32 getPrice();

private:
    // Does the path have all the points to get to the destination?
    bool complete = false;

    // List of WorldPositions to get to the destination.
    std::vector<WorldPosition> path = {};

    // The extra (loading/transport) time it takes to take this path.
    float extraCost = 0;

    bool calculated = false;

    // Temporary, not saved: true if the path was built in this generation run. See
    // setBuiltDuringRun.
    bool builtDuringRun = false;

    // Derived distance in yards
    float distance = 0.1f;

    // Calculated mobs level along the way.
    std::vector<uint8> maxLevelCreature = {0, 0, 0};  // mobs, horde, alliance

    // Calculated swiming distances along the way.
    float swimDistance = 0;

    TravelNodePathType pathType = TravelNodePathType::walk;
    uint32 pathObject = 0;

    /*
    //Is the path a portal/teleport to the destination?
    bool portal = false;
    //Area trigger Id
    uint32 portalId = 0;

    //Is the path transport based?
    bool transport = false;

    // Is the path a flightpath?
    bool flightPath = false;
    */
};

// A waypoint to travel from or to.
// Each node knows which other nodes can be reached without help.
class TravelNode
{
public:
    // Constructors
    TravelNode() {}

    TravelNode(WorldPosition point1, std::string const nodeName1 = "Travel Node",
               bool important1 = false)
    {
        nodeName = nodeName1;
        point = point1;
        important = important1;
    }

    TravelNode(TravelNode* baseNode)
    {
        nodeName = baseNode->nodeName;
        point = baseNode->point;
        important = baseNode->important;
    }

    // Setters
    void setLinked(bool linked1) { linked = linked1; }
    void setPoint(WorldPosition point1) { point = point1; }

    // The areaTrigger identity of the node. Ported from cmangos getAreaTriggerId().
    void setAreaTriggerId(uint32 id) { areaTriggerId = id; }
    uint32 getAreaTriggerId() { return areaTriggerId; }
    void setAreaTriggerTarget(bool target) { areaTriggerTarget = target; }
    bool isAreaTriggerTarget() { return areaTriggerTarget; }

    // Getters
    std::string const getName() { return nodeName; }
    WorldPosition* getPosition() { return &point; }
    std::unordered_map<TravelNode*, TravelNodePath>* getPaths() { return &paths; }
    std::unordered_map<TravelNode*, TravelNodePath*>* getLinks() { return &links; }
    bool isImportant() { return important; }
    bool isLinked() { return linked; }

    // Returns true if a different node has a structural (areaTrigger/transport/staticPortal) link to this node.
    bool hasStructuralIncoming();

    bool isTransport()
    {
        for (auto const& link : *getLinks())
            if (link.second->getPathType() == TravelNodePathType::transport)
                return true;

        return false;
    }

    uint32 getTransportId()
    {
        for (auto const& link : *getLinks())
            if (link.second->getPathType() == TravelNodePathType::transport)
                return link.second->getPathObject();

        return false;
    }

    bool isPortal()
    {
        for (auto const& link : *getLinks())
            if (link.second->getPathType() == TravelNodePathType::areaTrigger ||
                link.second->getPathType() == TravelNodePathType::staticPortal)
                return true;
        return false;
    }

    // A node is "structural" if it has an outgoing portal or transport link (isPortal/isTransport),
    // an areaTrigger id, is a teleport target, or has an incoming structural link (exit nodes).
    // The prune passes do not remove structural nodes. Thus the exit nodes of portals and
    // transports also stay.
    bool isStructural()
    {
        return isPortal() || isTransport() || getAreaTriggerId() ||
               isAreaTriggerTarget() || hasStructuralIncoming();
    }

    bool isWalking()
    {
        for (auto link : *getLinks())
            if (link.second->getPathType() == TravelNodePathType::walk)
                return true;

        return false;
    }

    // WorldLocation shortcuts
    uint32 GetMapId() { return point.GetMapId(); }
    float getX() { return point.GetPositionX(); }
    float getY() { return point.GetPositionY(); }
    float getZ() { return point.GetPositionZ(); }
    float getO() { return point.GetOrientation(); }
    float getDistance(WorldPosition pos) { return point.distance(pos); }
    float getDistance(TravelNode* node)
    {
        return point.distance(node->getPosition());
    }
    float fDist(TravelNode* node)
    {
        return point.fDist(node->getPosition());
    }
    float fDist(WorldPosition pos) { return point.fDist(pos); }

    TravelNodePath* setPathTo(TravelNode* node,
                              TravelNodePath path = TravelNodePath(),
                              bool isLink = true)
    {
        if (this != node)
        {
            paths[node] = path;
            if (isLink)
                links[node] = &paths[node];

            return &paths[node];
        }

        return nullptr;
    }

    bool hasPathTo(TravelNode* node)
    {
        return paths.find(node) != paths.end();
    }
    TravelNodePath* getPathTo(TravelNode* node)
    {
        return &paths[node];
    }
    bool hasCompletePathTo(TravelNode* node)
    {
        return hasPathTo(node) && getPathTo(node)->getComplete();
    }
    TravelNodePath* BuildPath(TravelNode* endNode, Unit* bot,
                              bool postProcess = false);

    static void ProbeLink(TravelNode* startNode, std::vector<WorldPosition> startPath, TravelNode* endNode, Unit* bot,
                          LinkProbeResult& result);

    void setLinkTo(TravelNode* node, float distance = 0.1f)
    {
        if (this != node)
        {
            if (!hasPathTo(node))
                setPathTo(node, TravelNodePath(distance));
            else
                links[node] = &paths[node];
        }
    }

    bool hasLinkTo(TravelNode* node)
    {
        return links.find(node) != links.end();
    }
    float linkCostTo(TravelNode* node)
    {
        return paths.find(node)->second.getDistance();
    }
    float linkDistanceTo(TravelNode* node)
    {
        return paths.find(node)->second.getDistance();
    }
    void removeLinkTo(TravelNode* node, bool removePaths = false);

    // Removes links to other nodes that can also be reached by passing another node.
    bool isUselessLink(TravelNode* farNode);
    bool cropUselessLinks();
    bool canCropWalkLinkTo(TravelNode* other);

    // Returns all nodes that the bot can reach from this node. With mapOnly, the BFS uses only
    // links that stay on the map of this node (no portals, flights, or areaTriggers to other maps).
    std::vector<TravelNode*> getNodeMap(bool importantOnly = false,
        std::vector<TravelNode*> ignoreNodes = {}, bool mapOnly = false);

    // Checks if it is even possible to route to this node.
    bool hasRouteTo(TravelNode* node, bool mapOnly = false)
    {
        if (!node)
            return false;

        if (mapOnly)
            return mapComponentId != 0 && mapComponentId == node->mapComponentId;

        return componentId != 0 && componentId == node->componentId;
    }

    uint32 getRouteSize() { return (uint32)getNodeMap().size(); }

    // Only TravelNodeMap::PrecomputeReachability() sets these values. 0 = not set.
    void setComponentId(uint32 id) { componentId = id; }
    uint32 getComponentId() { return componentId; }
    void setMapComponentId(uint32 id) { mapComponentId = id; }
    uint32 getMapComponentId() { return mapComponentId; }

    void print(bool printFailed = true);

protected:
    // Logical name of the node
    std::string nodeName;
    // WorldPosition of the node.
    WorldPosition point;

    // List of paths to other nodes.
    std::unordered_map<TravelNode*, TravelNodePath> paths;
    // List of links to other nodes.
    std::unordered_map<TravelNode*, TravelNodePath*> links;

    // The undirected connected-component ids that TravelNodeMap::PrecomputeReachability() sets.
    // 0 = not set. hasRouteTo uses them. Nodes in different components have no route. The same
    // component does not prove a route, because the components ignore the link direction.
    uint32 componentId = 0;
    uint32 mapComponentId = 0;

    // This node should not be removed
    bool important = false;

    // This node has been checked for nearby links
    bool linked = false;

    // The areaTrigger identity of the node (see setAreaTriggerId). 0 = not an areaTrigger entrance node.
    uint32 areaTriggerId = 0;

    // True when this node is the teleport destination of an areaTrigger (an exit node).
    bool areaTriggerTarget = false;

    // The cache for hasStructuralIncoming(): -1 = not calculated, 0/1 = result. The generation
    // makes the structural (areaTrigger/transport/staticPortal) links at its start, and the
    // walk-link crop passes do not remove them. Thus the incoming structural status does not
    // change during a generation run, and the cache is safe. The value is not saved.
    int8 structuralIncomingCache = -1;

    // This node is a (moving) transport.
    // bool transport = false;
    // Entry of transport.
    // uint32 transportId = 0;
};

// Route step type
enum class PathNodeType : uint8
{
    NODE_PREPATH = 0,
    NODE_PATH = 1,
    NODE_NODE = 2,
    NODE_AREA_TRIGGER = 3,
    NODE_TRANSPORT = 4,
    NODE_FLIGHTPATH = 5,
    // Value 6 is reserved. Do not use it.
    NODE_STATIC_PORTAL = 7
};

struct PathNodePoint
{
    WorldPosition point;
    PathNodeType type = PathNodeType::NODE_PATH;
    uint32 entry = 0;

    bool operator==(PathNodePoint const& p1) const
    {
        return point == p1.point && type == p1.type && entry == p1.entry;
    }

    bool isWalkable() const { return (uint8)type <= (uint8)PathNodeType::NODE_NODE; }
};

// A complete list of points the bots has to walk to or teleport to.
class TravelPath
{
public:
    TravelPath() {}
    TravelPath(std::vector<PathNodePoint> fullPath1)
    {
        fullPath = fullPath1;
    }
    TravelPath(std::vector<WorldPosition> path, PathNodeType type = PathNodeType::NODE_PATH, uint32 entry = 0)
    {
        addPath(path, type, entry);
    }

    void addPoint(PathNodePoint point) { fullPath.push_back(point); }
    void addPoint(WorldPosition point,
                  PathNodeType type = PathNodeType::NODE_PATH,
                  uint32 entry = 0)
    {
        fullPath.push_back(PathNodePoint{point, type, entry});
    }
    void addPath(std::vector<WorldPosition> path,
                 PathNodeType type = PathNodeType::NODE_PATH,
                 uint32 entry = 0)
    {
        for (auto& p : path)
            fullPath.push_back(PathNodePoint{p, type, entry});
    }
    void addPath(std::vector<PathNodePoint> newPath)
    {
        fullPath.insert(fullPath.end(), newPath.begin(), newPath.end());
    }
    void clear() { fullPath.clear(); }

    bool empty() const { return fullPath.empty(); }
    size_t size() const { return fullPath.size(); }
    PathNodePoint const& operator[](size_t idx) const { return fullPath[idx]; }
    std::vector<PathNodePoint> const& GetPath() const { return fullPath; }
    std::vector<PathNodePoint> const& GetPathRef() const { return fullPath; }
    WorldPosition getFront() { return fullPath.front().point; }
    WorldPosition getBack() { return fullPath.back().point; }

    std::vector<WorldPosition> getPointPath()
    {
        std::vector<WorldPosition> retVec;
        for (auto const& p : fullPath)
            retVec.push_back(p.point);
        return retVec;
    }

    bool makeShortCut(WorldPosition startPos, float maxDist, Unit* bot = nullptr);

    // When the destination is on the same map and not underwater, snaps the Z of each underwater
    // waypoint to the water surface.
    void surfaceSnapWaypoints(WorldPosition endPos);

    // Trims the path up to the given point. With `including`, it also removes the point.
    bool cutTo(PathNodePoint point, bool including);

    // Returns true if the next reachable segment is a special node (portal, area trigger,
    // transport, or flight path), and the bot is at the correct position to use it now.
    bool UpcomingSpecialMovement(Player* bot, float maxDist, bool onTransport);

    void ClipPath(PlayerbotAI* ai, Unit* mover, bool ignoreEnemyTargets = false);

    // Rejects navmesh paths that a player cannot walk: straight-line fallbacks, steep end stubs, and water without a
    // swim path.
    static bool IsPathCheating(std::vector<WorldPosition> const& path,
                               float endpointDistance, std::string* reason = nullptr);

    std::ostringstream const print();

private:

    std::vector<PathNodePoint>::iterator getNextPoint(WorldPosition startPos, float maxDist, bool onTransport);
    bool shouldMoveToNextPoint(WorldPosition startPos,
                               std::vector<PathNodePoint>::iterator beg,
                               std::vector<PathNodePoint>::iterator ed,
                               std::vector<PathNodePoint>::iterator p,
                               float& moveDist, float maxDist);

    std::vector<PathNodePoint> fullPath;
};

// An stored A* search that gives a complete route from one node to another.
class TravelNodeRoute
{
public:
    TravelNodeRoute() {}
    TravelNodeRoute(std::vector<TravelNode*> nodes1)
    {
        nodes = nodes1;
    }
    bool isEmpty() { return nodes.empty(); }

    bool hasNode(TravelNode* node)
    {
        return findNode(node) != nodes.end();
    }
    float getTotalDistance();

    std::vector<TravelNode*> const& getNodes() { return nodes; }

    TravelPath BuildPath(std::vector<WorldPosition> pathToStart = {}, std::vector<WorldPosition> pathToEnd = {},
                         Unit* bot = nullptr);

    std::ostringstream const print();

private:
    std::vector<TravelNode*>::iterator findNode(TravelNode* node)
    {
        return std::find(nodes.begin(), nodes.end(), node);
    }
    std::vector<TravelNode*> nodes;
};

// A node container to aid A* calculations with nodes.
class TravelNodeStub
{
public:
    TravelNodeStub(TravelNode* dataNode1) { dataNode = dataNode1; }

    TravelNode* dataNode;
    float totalCost = 0.0f;
    float costFromStart = 0.0f;
    float heuristic = 0.0f;
    bool open = false;
    bool closed = false;
    TravelNodeStub* parent = nullptr;
    uint32 currentGold = 0;
};

// The container of all nodes.
class TravelNodeMap
{
public:
    static TravelNodeMap& instance()
    {
        static TravelNodeMap instance;

        return instance;
    }

    TravelNode* addNode(WorldPosition pos, std::string const preferedName = "Travel Node", bool isImportant = false,
                        bool checkDuplicate = true, bool transport = false, uint32 transportId = 0);
    void removeNode(TravelNode* node);
    void removeNodes()
    {
        while (!_nodes.empty())
            removeNode(_nodes.back());
    }

    // Get all nodes
    std::vector<TravelNode*> const& getNodes() { return _nodes; }
    std::vector<TravelNode*> getNodes(WorldPosition pos, float range = -1);

    // Find nearest node.
    TravelNode* getNode(TravelNode* sameNode)
    {
        for (auto& node : _nodes)
        {
            if (node->getName() == sameNode->getName()
                && *node->getPosition() == *sameNode->getPosition())
                return node;
        }

        return nullptr;
    }

    TravelNode* getNode(WorldPosition pos, std::vector<WorldPosition>& ppath, Unit* bot = nullptr, float range = -1);
    TravelNode* getNode(WorldPosition pos, Unit* bot = nullptr, float range = -1)
    {
        std::vector<WorldPosition> ppath;
        return getNode(pos, ppath, bot, range);
    }

    WorldPosition GetTransportDock(WorldPosition const& shipPos, uint32 entry, float maxDist, bool level = false);

    static WorldPosition GetLiftFloor(uint32 entry, WorldPosition const& origin);
    static bool IsLiftDecoration(uint32 entry);

    // Get Random Node
    TravelNode* getRandomNode(WorldPosition pos)
    {
        std::vector<TravelNode*> rNodes = getNodes(pos);
        if (rNodes.empty())
            return nullptr;

        return rNodes[urand(0, rNodes.size() - 1)];
    }

    // The default limit of A* node expansions for a routing request at runtime.
    static constexpr uint32 SEARCH_BUDGET_DEFAULT = 2000;

    // No limit. Callers during the generation must use this value, so that the saved graph
    // does not depend on the runtime budget.
    static constexpr uint32 SEARCH_BUDGET_UNLIMITED = 0;

    // Finds the best nodePath between two nodes (A* on the node graph). For a goal on a different
    // map, the route can end at the first walkable node on the map of the goal, not at the goal.
    // The caller finds this case with back() != goal. The executor makes a new plan after the
    // map crossing. searchBudget limits the expansions. When the budget is used up, the function
    // returns an empty route, the same as when there is no route.
    TravelNodeRoute GetNodeRoute(TravelNode* start, TravelNode* goal, Player* bot,
                                 uint32 searchBudget = SEARCH_BUDGET_DEFAULT, int64 presetGold = -1,
                                 bool* budgetExhausted = nullptr);

    // Selects the nearest start and end nodes for two world positions and runs A* between them.
    // Only the debug command uses it. A route to a different map can end at a map seam, not at
    // the end node.
    TravelNodeRoute FindRouteNearestNodes(WorldPosition startPos, WorldPosition endPos,
                                          std::vector<WorldPosition>& startPath, Player* bot = nullptr);

    void setHasToGen() { hasToGen = true; }

    void generateNpcNodes();
    void generateStartNodes();
    void generateAreaTriggerNodes();
    void generateNodes();
    void generateTransportNodes();
    void generatePortalNodes();
    void makeDockNode(TravelNode* node, WorldPosition exitPos,
                      std::string const dockName);
    bool FindPierWaitPoint(Map* map, WorldPosition stop, float maxRise, WorldPosition& waitPoint);
    void generateZoneMeanNodes();

    void generateWalkPathMap(uint32 mapId);
    void generateWalkPaths();
    void generateHelperNodes(uint32 mapId);
    void generateHelperNodes();
    void removeUselessPaths();
    void removeCheatingPaths();
    void calculatePathCosts();
    void generateTaxiPaths();
    void generatePaths();

    void generateAll();

    void Init();

    void printMap();

    void printNodeStore();
    void saveNodeStore();
    void LoadNodeStore();

    void calcMapOffset();
    WorldPosition getMapOffset(uint32 mapId);

    // Taxi graph (BFS-based path lookup between taxi nodes)
    void InitTaxiGraph();
    std::vector<uint32> FindTaxiPath(uint32 fromNode, uint32 toNode);

    void PrecomputeReachability(bool reportComponents = false);

    uint32 WriteLinkFailReport();

    std::vector<std::string> DescribeLinkProbe(TravelNode* from, WorldPosition fromPos, TravelNode* to);

    TravelPath GetFullPath(WorldPosition botPos,
        WorldPosition destination, Unit* bot = nullptr);

    std::shared_timed_mutex m_nMapMtx;

private:
    TravelNodeMap() = default;
    ~TravelNodeMap() = default;

    TravelNodeMap(TravelNodeMap const&) = delete;
    TravelNodeMap& operator=(TravelNodeMap const&) = delete;

    TravelNodeMap(TravelNodeMap&&) = delete;
    TravelNodeMap& operator=(TravelNodeMap&&) = delete;

    // Logs the componentId partition that PrecomputeReachability calculated: a summary at INFO,
    // and the data for each component at DEBUG.
    void logComponentConnectivity();

    static uint32 TravelBudgetFor(Player* bot);
    uint32 pruneCheatingWalkLinks(std::vector<TravelNode*> const& scanNodes);

    // Taxi graph internals
    void BuildTaxiGraph();
    void ComputeAllPaths();
    std::unordered_map<uint32, uint32> BFS(uint32 startNode);
    std::vector<uint32> BuildPath(uint32 fromNode, uint32 toNode,
                                  std::unordered_map<uint32, uint32> const& parentMap);

    std::unordered_map<uint32, std::vector<uint32>> taxiGraph;
    std::map<uint32, std::map<uint32, std::vector<uint32>>> taxiPathCache;

    std::vector<TravelNode*> _nodes;

    std::vector<std::pair<uint32, WorldPosition>> mapOffsets;

    bool hasToSave = false;
    bool hasToGen = false;
    bool hasToFullGen = false;
    bool initialized = false;
};

#define sTravelNodeMap TravelNodeMap::instance()

#endif
