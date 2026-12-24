/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 *
 * Travel path execution (TravelPath::ClipPath, cutTo, getNextPoint, shouldMoveToNextPoint,
 * UpcomingSpecialMovement, makeShortCut), node generation (generateHelperNodes, generateTransportNodes,
 * makeDockNode, generatePortalNodes, generateWalkPathMap) and the BuildPath reverse-path stitching ported
 * from the CMaNGOS playerbots project (https://github.com/cmangos/playerbots), GPL v2, with modifications
 * for AzerothCore.
 * Original authors:
 *   Sebastiaan Keek (mostlikely4r) <sebastiaan.keek@gmail.com>
 *   Cyberium <cyberium@users.noreply.github.com>
 */

#include "TravelNode.h"
#include "PlayerbotsDatabase.h"
#include "BudgetValues.h"
#include "ConditionMgr.h"
#include "DatabaseEnv.h"
#include "LastMovementValue.h"
#include "Map.h"
#include "MapMgr.h"
#include "ModelIgnoreFlags.h"
#include "PathGenerator.h"
#include "Playerbots.h"
#include "RaceMgr.h"
#include "ServerFacade.h"
#include "StringFormat.h"
#include "Timer.h"
#include "Transport.h"
#include "TransportMgr.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <limits>
#include <queue>
#include <regex>
#include <unordered_set>

namespace
{
    constexpr uint32 DISPLAY_ID_PLUNGER = 808;
    constexpr uint32 DISPLAY_ID_SUBWAY = 3831;
    constexpr uint32 DISPLAY_ID_VATOR = 807;
    constexpr uint32 DISPLAY_ID_UNDERVATOR = 455;
    constexpr uint32 DISPLAY_ID_BOAT = 3015;
    constexpr uint32 DISPLAY_ID_ZEPPELIN = 3031;
    constexpr uint32 DISPLAY_ID_MOONSPRAY = 7087;
    constexpr uint32 CHEAT_GOLD_BUDGET = 10000000;
    constexpr float FLIGHT_MASTER_HANDOFF_DISTANCE = 20.0f;
    constexpr float TRANSPORT_DOCK_REACHED_DISTANCE = 5.0f;
    constexpr float AREA_TRIGGER_EXIT_ADJACENT_DISTANCE = 20.0f;

    constexpr uint32 MIN_STRUCTURAL_WALK_LINKS = 3;

    struct LiftFloorOffset
    {
        uint32 entry;
        float x;
        float y;
        float z;
    };

    constexpr std::array<LiftFloorOffset, 2> LIFT_FLOOR_OFFSETS = {{
        {190118, 11.5f, 0.6f, 84.84f},
        {183788, -254.7f, -51.9f, 0.24f},
    }};

    constexpr std::array<uint32, 2> LIFT_DECORATIONS = {186452, 190119};

    constexpr std::array<uint32, 1> QUEST_SHIPS = {187038};

    uint64 TaxiEdgeKey(uint32 from, uint32 to)
    {
        return (uint64(from) << 32) | uint64(to);
    }
}

// Prints all path properties as a comma-separated string (in the same order as the constructor arguments).
std::string const TravelNodePath::print()
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(1);
    out << distance << "f,";
    out << extraCost << "f,";
    out << std::to_string(uint8(pathType)) << ",";
    out << pathObject << ",";
    out << (calculated ? "true" : "false") << ",";
    out << std::to_string(maxLevelCreature[0]) << "," << std::to_string(maxLevelCreature[1]) << ","
        << std::to_string(maxLevelCreature[2]) << ",";
    out << swimDistance << "f";

    return out.str().c_str();
}

// Reads the stored path and collects the data that getCost() needs: the total distance, the swim
// distance, and the highest-level hostile, alliance, and horde creatures near the route.
void TravelNodePath::calculateCost(bool distanceOnly)
{
    std::unordered_map<FactionTemplateEntry const*, bool> aReact, hReact;

    bool aFriend, hFriend;

    if (calculated)
        return;

    distance = 0.1f;
    maxLevelCreature = {0, 0, 0};
    swimDistance = 0;

    // Scan for near creatures only at each 40y, so that the scan is fast. The distance and swim totals
    // use all waypoints.
    constexpr float CREATURE_SAMPLE_INTERVAL = 40.0f;
    WorldPosition lastScan = WorldPosition();

    WorldPosition lastPoint = WorldPosition();
    for (auto& point : path)
    {
        if (!distanceOnly && (!lastScan || point.distance(lastScan) >= CREATURE_SAMPLE_INTERVAL))
        {
            lastScan = point;
            for (CreatureData const* cData : point.getCreaturesNear(50))  // The aggro radius + 5
            {
                CreatureTemplate const* cInfo = sObjectMgr->GetCreatureTemplate(cData->id);
                if (cInfo)
                {
                    FactionTemplateEntry const* factionEntry = sFactionTemplateStore.LookupEntry(cInfo->faction);

                    if (aReact.find(factionEntry) == aReact.end())
                        aReact.insert(std::make_pair(
                            factionEntry, Unit::GetFactionReactionTo(
                                              factionEntry, sFactionTemplateStore.LookupEntry(1)) > REP_NEUTRAL));
                    aFriend = aReact.find(factionEntry)->second;

                    if (hReact.find(factionEntry) == hReact.end())
                        hReact.insert(std::make_pair(
                            factionEntry, Unit::GetFactionReactionTo(
                                              factionEntry, sFactionTemplateStore.LookupEntry(2)) > REP_NEUTRAL));
                    hFriend = hReact.find(factionEntry)->second;

                    if (maxLevelCreature[0] < cInfo->maxlevel && !aFriend && !hFriend)
                        maxLevelCreature[0] = cInfo->maxlevel;
                    if (maxLevelCreature[1] < cInfo->maxlevel && aFriend && !hFriend)
                        maxLevelCreature[1] = cInfo->maxlevel;
                    if (maxLevelCreature[2] < cInfo->maxlevel && !aFriend && hFriend)
                        maxLevelCreature[2] = cInfo->maxlevel;
                }
            }
        }

        if (lastPoint && point.GetMapId() == lastPoint.GetMapId())
        {
            if (!distanceOnly && (point.isInWater() || lastPoint.isInWater()))
                swimDistance += point.distance(lastPoint);

            distance += point.distance(lastPoint);
        }

        lastPoint = point;
    }

    if (!distanceOnly)
        calculated = true;
}

// The estimated time (in seconds) that this bot needs to travel the path. Returns -1 if the bot
// cannot use the path (a portal that the bot cannot use, a dead bot, or a taxi that is unknown or too expensive).
float TravelNodePath::getCost(Player* bot, uint32 cGold)
{
    float modifier = 1.0f;  // Global modifier
    float timeCost = 0.1f;
    float runDistance = distance - swimDistance;
    float speed = 8.0f;      // default run speed
    float swimSpeed = 4.0f;  // default swim speed.

    if (bot)
    {
        if (getPathType() == TravelNodePathType::staticPortal && pathObject)
        {
            // A faction portal (the Dalaran enclaves, the faction Shattrath portals) is only for its
            // own faction. The game teleports all other players out of the enclave.
            if (GameObjectTemplateAddon const* addon = sObjectMgr->GetGameObjectTemplateAddon(pathObject))
            {
                FactionTemplateEntry const* faction =
                    addon->faction ? sFactionTemplateStore.LookupEntry(addon->faction) : nullptr;
                if (faction && Unit::GetFactionReactionTo(faction, bot->GetFactionTemplateEntry()) < REP_NEUTRAL)
                    return -1.0f;
            }

            // Spell conditions can block a portal cast, for example level 58 for Portal to Blasted Lands.
            GameObjectTemplate const* goTemplate = sObjectMgr->GetGameObjectTemplate(pathObject);
            if (goTemplate && goTemplate->type == GAMEOBJECT_TYPE_SPELLCASTER && goTemplate->spellcaster.spellId)
            {
                ConditionList const conditions = sConditionMgr->GetConditionsForNotGroupedEntry(
                    CONDITION_SOURCE_TYPE_SPELL, goTemplate->spellcaster.spellId);
                if (!conditions.empty())
                {
                    ConditionSourceInfo condInfo(bot);
                    if (!sConditionMgr->IsObjectMeetToConditions(condInfo, conditions))
                        return -1.0f;
                }
            }
        }

        if (getPathType() == TravelNodePathType::flightPath && pathObject)
        {
            if (!bot->IsAlive())
                return -1.0f;

            TaxiPathEntry const* taxiPath = sTaxiPathStore.LookupEntry(pathObject);

            if (!taxiPath)
                return -1.0f;

            if (taxiPath->price > cGold)
                return -1.0f;

            if (!bot->isTaxiCheater() && !bot->m_taxi.IsTaximaskNodeKnown(taxiPath->to))
                return -1.0f;

            TaxiNodesEntry const* startTaxiNode = sTaxiNodesStore.LookupEntry(taxiPath->from);
            TaxiNodesEntry const* endTaxiNode = sTaxiNodesStore.LookupEntry(taxiPath->to);
            if (!startTaxiNode || !endTaxiNode ||
                !startTaxiNode->MountCreatureID[bot->GetTeamId() == TEAM_ALLIANCE ? 1 : 0] ||
                !endTaxiNode->MountCreatureID[bot->GetTeamId() == TEAM_ALLIANCE ? 1 : 0])
                return -1.0f;
        }

        speed = bot->GetSpeed(MOVE_RUN);
        swimSpeed = bot->GetSpeed(MOVE_SWIM);

        if (bot->HasSpell(1066))
            swimSpeed *= 1.5;

        uint32 level = bot->GetLevel();
        bool isAlliance = Unit::GetFactionReactionTo(bot->GetFactionTemplateEntry(),
                                                     sFactionTemplateStore.LookupEntry(1)) > REP_NEUTRAL;

        int factionAnnoyance = 0;
        if (maxLevelCreature.size() > 0)
        {
            int mobAnnoyance = (maxLevelCreature[0] - level) - 10;  // Mobs 10 levels below do not bother us.

            if (isAlliance)
                factionAnnoyance = (maxLevelCreature[2] - level) - 10;  // The same for opposite-faction guards.
            else if (!isAlliance)
                factionAnnoyance = (maxLevelCreature[1] - level) - 10;

            if (mobAnnoyance > 0)
                modifier += 0.1 * mobAnnoyance;  // For each level the whole path takes 10% longer.
            if (factionAnnoyance > 0)
                modifier += 0.3 * factionAnnoyance;  // For each level, the full path takes 30% longer.
        }
    }
    else if (getPathType() == TravelNodePathType::flightPath)
        return -1.0f;

    if (getPathType() != TravelNodePathType::walk)
        timeCost = extraCost * modifier;
    else
        timeCost = (runDistance / speed + swimDistance / swimSpeed) * modifier;

    return timeCost;
}

bool TravelNodePath::SetTransportRideCost(uint32 entry)
{
    constexpr float MEAN_WAIT_SHARE_OF_ROUND_TRIP = 0.5f;

    GameObjectTemplate const* goInfo = sObjectMgr->GetGameObjectTemplate(entry);
    if (!goInfo || goInfo->type != GAMEOBJECT_TYPE_MO_TRANSPORT || !goInfo->moTransport.moveSpeed)
        return false;

    TransportTemplate const* transport = sTransportMgr->GetTransportTemplate(entry);
    if (!transport)
        return false;

    float rideLength = 0.0f;
    for (size_t i = 1; i < path.size(); ++i)
        if (path[i].GetMapId() == path[i - 1].GetMapId())
            rideLength += path[i].distance(path[i - 1]);

    float const roundTrip = float(transport->pathTime) / IN_MILLISECONDS;
    extraCost = rideLength / goInfo->moTransport.moveSpeed + roundTrip * MEAN_WAIT_SHARE_OF_ROUND_TRIP;
    return true;
}

uint32 TravelNodePath::getPrice()
{
    if (getPathType() != TravelNodePathType::flightPath)
        return 0;

    if (!pathObject)
        return 0;

    TaxiPathEntry const* taxiPath = sTaxiPathStore.LookupEntry(pathObject);

    if (!taxiPath)
        return 0;

    return taxiPath->price;
}

namespace
{
struct LinkAttemptStats
{
    uint32 attempts = 0;
    uint32 accepted = 0;
    uint32 noPath = 0;
    uint32 shortEnd = 0;
    uint32 rejected = 0;
    std::map<std::string, uint32> reasons;
    float bestGap = -1.0f;
    float bestDz = 0.0f;
    std::string bestTarget;
};

std::unordered_map<TravelNode*, LinkAttemptStats> linkAttemptStats;

void RecordLinkAttempt(TravelNode* startNode, TravelNode* endNode, LinkProbeResult const& probe, bool accepted)
{
    LinkAttemptStats& stats = linkAttemptStats[startNode];
    ++stats.attempts;

    if (accepted)
    {
        ++stats.accepted;
        return;
    }

    if (!probe.cheatReason.empty())
    {
        ++stats.rejected;
        ++stats.reasons[probe.cheatReason.substr(0, probe.cheatReason.find(' '))];
        return;
    }

    if (probe.forwardSize <= 1)
    {
        ++stats.noPath;
        return;
    }

    ++stats.shortEnd;

    WorldPosition const* endPos = endNode->getPosition();
    float const gap = probe.forwardEnd.GetExactDist2d(endPos);
    if (stats.bestGap < 0.0f || gap < stats.bestGap)
    {
        stats.bestGap = gap;
        stats.bestDz = probe.forwardEnd.GetPositionZ() - endPos->GetPositionZ();
        stats.bestTarget = endNode->getName();
    }
}

std::string CsvQuote(std::string const& text)
{
    std::string quoted = "\"";
    for (char const c : text)
    {
        if (c == '"')
            quoted += '"';
        quoted += c;
    }
    return quoted + "\"";
}
}  // namespace

void TravelNode::ProbeLink(TravelNode* startNode, std::vector<WorldPosition> startPath, TravelNode* endNode, Unit* bot,
                           LinkProbeResult& result)
{
    result = LinkProbeResult();

    WorldPosition* endPos = endNode->getPosition();
    WorldPosition startPos = startPath.front();

    std::vector<WorldPosition> path = endPos->getPathFromPath(std::move(startPath), bot, 40, &result.probe);

    bool canPath = endPos->isPathTo(path);  // Check if the path reaches the destination.

    result.forwardSize = path.size();
    result.forwardEnd = path.empty() ? startPos : path.back();
    result.reached = canPath;

    bool const startIsPlain = !startNode || (!startNode->isTransport() && !startNode->isPortal() &&
                                             !startNode->getAreaTriggerId() && !startNode->hasStructuralIncoming());
    if (!canPath && startIsPlain &&
        (endNode->getAreaTriggerId() || endNode->isTransport() || endNode->isPortal() ||
         endNode->hasStructuralIncoming()))
    {
        Map* map = endPos->getMap();
        bool const bridgeClear =
            !path.empty() &&
            (!map || map->isInLineOfSight(path.back().GetPositionX(), path.back().GetPositionY(),
                                          path.back().GetPositionZ() + 2.0f, endPos->GetPositionX(),
                                          endPos->GetPositionY(), endPos->GetPositionZ() + 2.0f, PHASEMASK_NORMAL,
                                          LINEOFSIGHT_CHECK_VMAP, VMAP::ModelIgnoreFlags::Nothing));
        if (bridgeClear && endPos->isPathTo(path, 20.0f))
        {
            if (path.back().distance(endPos) > 1.0f)
            {
                float mx = (endPos->GetPositionX() + path.back().GetPositionX()) * 0.5f;
                float my = (endPos->GetPositionY() + path.back().GetPositionY()) * 0.5f;
                float mz = (endPos->GetPositionZ() + path.back().GetPositionZ()) * 0.5f;
                path.emplace_back(endPos->GetMapId(), mx, my, mz);
            }
            path.push_back(*endPos);
            canPath = true;
            result.bridged = true;
        }
    }

    if (canPath && TravelPath::IsPathCheating(path, startPos.distance(endPos), &result.cheatReason))
        canPath = false;

    result.accepted = canPath;
    result.path = std::move(path);
}

// Builds (or completes) the walkable path from this node to endNode. If that fails, it uses the
// reverse direction. Returns the stored path.
TravelNodePath* TravelNode::BuildPath(TravelNode* endNode, Unit* bot, bool postProcess)
{
    if (GetMapId() != endNode->GetMapId())
        return nullptr;

    TravelNodePath* returnNodePath;

    if (!hasPathTo(endNode))  // Create path if it doesn't exists
        returnNodePath = setPathTo(endNode, TravelNodePath(), false);
    else
        returnNodePath = getPathTo(endNode);  // Get the exsisting path.

    if (returnNodePath->getComplete())  // Path is already complete. Return it.
        return returnNodePath;

    std::vector<WorldPosition> path = returnNodePath->GetPath();

    if (path.empty())
        path = {*getPosition()};  // Start the path from the current Node.

    WorldPosition* endPos = endNode->getPosition();  // Build the path to the end Node.

    LinkProbeResult probe;
    ProbeLink(this, std::move(path), endNode, bot, probe);
    path = std::move(probe.path);
    bool canPath = probe.accepted;
    std::string cheatReason = probe.cheatReason;

    if (!cheatReason.empty())
    {
        if (sPlayerbotAIConfig.HasLog("cheat.csv"))
        {
            std::ostringstream out;
            out << "buildgate," << getName() << "," << endNode->getName() << ","
                << path.size() << ",";
            WorldPosition().printWKT({*getPosition(), *endNode->getPosition()}, out, 1);
            out << cheatReason << ",";
            sPlayerbotAIConfig.Log("cheat.csv", out.str().c_str());
        }
    }

    // Store the partial forward attempt before the reverse attempt. The recursive
    // endNode->BuildPath below can read the state of this path.
    returnNodePath->setPath(path);
    returnNodePath->setComplete(canPath);

    // Make sure that the reverse path exists. Build it if necessary. The recursion stops,
    // because BuildPath returns immediately when a path is complete.
    TravelNodePath* backNodePath = nullptr;
    if (!endNode->hasPathTo(this))
        backNodePath = endNode->BuildPath(this, bot, postProcess);
    else
        backNodePath = endNode->getPathTo(this);

    // A transport path (an airship route) is not a walk link. Do not reverse it.
    if (!canPath && backNodePath && backNodePath->getPathType() == TravelNodePathType::walk)
    {
        std::vector<WorldPosition> backPath = backNodePath->GetPath();
        if (!backPath.empty())
        {
            if (backNodePath->getComplete())
            {
                std::reverse(backPath.begin(), backPath.end());
                path = backPath;
                canPath = true;
            }
            else if (!path.empty() && path.back().distance(&backPath.back()) < 5.0f)
            {
                std::reverse(backPath.begin(), backPath.end());
                path.insert(path.end(), backPath.begin(), backPath.end());

                // A rejected partial path keeps its geometry, so the reverse half can contain a jump.
                canPath =
                    !TravelPath::IsPathCheating(path, getPosition()->distance(endNode->getPosition()), &cheatReason);

                if (!canPath && sPlayerbotAIConfig.HasLog("cheat.csv"))
                {
                    std::ostringstream out;
                    out << "stitch," << getName() << "," << endNode->getName() << ","
                        << path.size() << ",";
                    WorldPosition().printWKT({*getPosition(), *endNode->getPosition()}, out, 1);
                    out << cheatReason << ",";
                    sPlayerbotAIConfig.Log("cheat.csv", out.str().c_str());
                }
            }
        }
    }

    // A complete reverse path is used without a check. Only the joined path above needs a new check.
    returnNodePath->setComplete(canPath);

    if (sPlayerbotAIConfig.HasLog("linkfail.csv"))
        RecordLinkAttempt(this, endNode, probe, canPath);

    if (sPlayerbotAIConfig.HasLog("buildpath.csv"))
    {
        Unit* meshUnit = bot ? bot : TravelMgr::instance().GetPathingCreature(GetMapId());
        float startMeshH = -1.0f, startMeshV = 0.0f, endMeshH = -1.0f, endMeshV = 0.0f;
        if (!getPosition()->GetNavMeshOffset(meshUnit, startMeshH, startMeshV))
            startMeshH = -1.0f;
        if (!endPos->GetNavMeshOffset(meshUnit, endMeshH, endMeshV))
            endMeshH = -1.0f;

        WorldPosition* sp = getPosition();
        WorldPosition const& fe = probe.forwardEnd;
        sPlayerbotAIConfig.Log(
            "buildpath.csv", "%s",
            Acore::StringFormat(
                "{},{},{:.1f} {:.1f} {:.1f},{:.1f} {:.1f} {:.1f},{},{:.1f} {:.1f} {:.1f},{:.1f},{},{},{},"
                "{},{:#04x},{},{},{:.1f},{:.1f},{:.1f},{:.1f}",
                getName(), endNode->getName(), sp->GetPositionX(), sp->GetPositionY(), sp->GetPositionZ(),
                endPos->GetPositionX(), endPos->GetPositionY(), endPos->GetPositionZ(), probe.forwardSize,
                fe.GetPositionX(), fe.GetPositionY(), fe.GetPositionZ(),
                fe.GetExactDist(endPos->GetPositionX(), endPos->GetPositionY(), endPos->GetPositionZ()),
                probe.reached ? 1 : 0, canPath ? 1 : 0, cheatReason, probe.probe.steps, probe.probe.lastPathType,
                PathProbeStopName(probe.probe.stop), probe.bridged ? 1 : 0, startMeshH, startMeshV, endMeshH, endMeshV)
                .c_str());
    }

    // Mark this path as generated in the current run. Thus the cheating-link sweep
    // examines only new links, and not the curated links from the DB.
    returnNodePath->setBuiltDuringRun(true);

    if (canPath && !hasLinkTo(endNode))
        setLinkTo(endNode, true);

    returnNodePath->setPath(path);

    if (!returnNodePath->getCalculated())
    {
        returnNodePath->calculateCost(!postProcess);
    }

    if (canPath && endNode->hasPathTo(this) && !endNode->hasLinkTo(this))
    {
        TravelNodePath* backNodePath = endNode->getPathTo(this);

        std::vector<WorldPosition> reversePath = path;
        reverse(reversePath.begin(), reversePath.end());
        backNodePath->setPath(reversePath);
        backNodePath->setBuiltDuringRun(true);
        endNode->setLinkTo(this, true);

        if (!backNodePath->getCalculated())
        {
            backNodePath->calculateCost(!postProcess);
        }
    }

    return returnNodePath;
}

// Removes the link to the given node. When node is nullptr, it removes all references
// to this node in the graph.
void TravelNode::removeLinkTo(TravelNode* node, bool removePaths)
{
    if (node)  // Unlink this specific node
    {
        if (removePaths)
            paths.erase(node);

        links.erase(node);
    }
    else
    {
        // Remove all references to this node.
        for (auto& node : TravelNodeMap::instance().getNodes())
        {
            if (node->hasPathTo(this))
                node->removeLinkTo(this, removePaths);
        }
        links.clear();
        paths.clear();
    }
}

bool TravelNode::hasStructuralIncoming()
{
    if (structuralIncomingCache >= 0)
        return structuralIncomingCache != 0;

    bool found = false;
    for (auto& other : TravelNodeMap::instance().getNodes())
    {
        if (other == this)
            continue;

        if (!other->hasLinkTo(this))
            continue;

        TravelNodePathType const type = other->getPathTo(this)->getPathType();
        if (type == TravelNodePathType::areaTrigger ||
            type == TravelNodePathType::transport ||
            type == TravelNodePathType::staticPortal)
        {
            found = true;
            break;
        }
    }

    structuralIncomingCache = found ? 1 : 0;
    return found;
}

std::vector<TravelNode*> TravelNode::getNodeMap(bool importantOnly, std::vector<TravelNode*> ignoreNodes, bool mapOnly)
{
    std::vector<TravelNode*> openList;
    std::vector<TravelNode*> closeList;

    openList.push_back(this);

    uint32 i = 0;

    while (i < openList.size())
    {
        TravelNode* currentNode = openList[i];

        i++;

        if (!importantOnly || currentNode->isImportant())
            closeList.push_back(currentNode);

        for (auto& nextPath : *currentNode->getLinks())
        {
            TravelNode* nextNode = nextPath.first;

            if (mapOnly && nextNode->GetMapId() != GetMapId())
                continue;

            if (std::find(openList.begin(), openList.end(), nextNode) == openList.end())
            {
                if (ignoreNodes.empty() ||
                    std::find(ignoreNodes.begin(), ignoreNodes.end(), nextNode) == ignoreNodes.end())
                    openList.push_back(nextNode);
            }
        }
    }

    return closeList;
}

bool TravelNode::isUselessLink(TravelNode* farNode)
{
    if (getPathTo(farNode)->getPathType() != TravelNodePathType::walk)
        return false;

    float farLength;
    TravelNodePath* farPath = nullptr;
    if (hasLinkTo(farNode))
    {
        farPath = getPathTo(farNode);
        farLength = farPath->getDistance();

        if (getAreaTriggerId())
        {
            bool farIsTarget = farNode->isAreaTriggerTarget();

            for (auto& link : *getLinks())
            {
                TravelNode* nearNode = link.first;

                if (farNode == nearNode)
                    continue;

                if (farNode->GetMapId() != nearNode->GetMapId())
                    continue;

                if (!farIsTarget && nearNode->isAreaTriggerTarget() &&
                    getDistance(nearNode) < AREA_TRIGGER_EXIT_ADJACENT_DISTANCE)
                    return true;
            }
        }
    }
    else
        farLength = getDistance(farNode);

    for (auto& link : *getLinks())
    {
        TravelNode* nearNode = link.first;
        WorldPosition nearPos = *nearNode->getPosition();
        float nearLength = link.second->getDistance();

        if (farNode == nearNode)
            continue;

        if (farNode->hasLinkTo(this) && !nearNode->hasLinkTo(this))
            continue;

        // A later pass can remove an AreaTrigger node. Do not use it as the
        // alternate route.
        if (nearNode->getAreaTriggerId())
            continue;

        if (nearNode->hasLinkTo(farNode))
        {
            // Is it quicker to go past second node to reach first node instead of going directly?
            if (nearLength + nearNode->linkDistanceTo(farNode) < farLength * 1.1)
                return true;

            // If the direct path goes very near to this neighbour, the direct
            // link is redundant.
            if (farPath && !farPath->GetPath().empty())
                if (nearPos.closestSq(farPath->GetPath()).distance(nearPos) < INTERACTION_DISTANCE)
                    return true;
        }
        else
        {
            // Portal and flight edges cost almost nothing. With them, almost all walk links seem redundant.
            if (!nearNode->hasRouteTo(farNode, true))
                continue;

            // Use an unlimited budget. A "no route" result from a used-up budget gives
            // "no alternate", and then the saved graph keeps too many links.
            TravelNodeRoute route = TravelNodeMap::instance().GetNodeRoute(
                nearNode, farNode, nullptr, TravelNodeMap::SEARCH_BUDGET_UNLIMITED);

            if (route.isEmpty())
                continue;

            if (route.hasNode(this))
                continue;

            bool leavesMap = false;
            for (TravelNode* routeNode : route.getNodes())
            {
                if (routeNode->GetMapId() != GetMapId())
                {
                    leavesMap = true;
                    break;
                }
            }
            if (leavesMap)
                continue;

            // Is it quicker to go past second (and multiple) nodes to reach the first node instead of going directly?
            if (nearLength + route.getTotalDistance() < farLength * 1.1)
                return true;
        }
    }

    return false;
}

bool TravelNode::canCropWalkLinkTo(TravelNode* other)
{
    if (!isStructural())
        return true;

    uint32 walkLinks = 0;
    TravelNode* shortest = nullptr;
    float best = std::numeric_limits<float>::max();
    for (auto& link : *getLinks())
    {
        if (link.second->getPathType() != TravelNodePathType::walk)
            continue;

        ++walkLinks;
        if (link.second->getDistance() < best)
        {
            best = link.second->getDistance();
            shortest = link.first;
        }
    }

    return walkLinks > MIN_STRUCTURAL_WALK_LINKS && shortest != other;
}

bool TravelNode::cropUselessLinks()
{
    bool hasRemoved = false;

    for (auto& firstLink : *getPaths())
    {
        TravelNode* farNode = firstLink.first;

        // The crop must be permitted at both endpoints. Each structural endpoint keeps
        // its minimum number of links and its shortest walk approach.
        if (!canCropWalkLinkTo(farNode) || !farNode->canCropWalkLinkTo(this))
            continue;

        // Decide both directions before a removal. If not, the crop can remove both links of a pair.
        bool const forwardUseless = this->hasLinkTo(farNode) && this->isUselessLink(farNode);
        bool const reverseUseless = farNode->hasLinkTo(this) && farNode->isUselessLink(this);

        if (forwardUseless)
        {
            // Remove one direction only. One-way links (ledge drops, teleports)
            // are valid.
            this->removeLinkTo(farNode);
            hasRemoved = true;

            if (sPlayerbotAIConfig.HasLog("crop.csv"))
            {
                std::ostringstream out;
                out << getName() << ",";
                out << farNode->getName() << ",";
                WorldPosition().printWKT({*getPosition(), *farNode->getPosition()}, out, 1);
                out << std::fixed;

                sPlayerbotAIConfig.Log("crop.csv", out.str().c_str());
            }
        }

        if (reverseUseless)
        {
            farNode->removeLinkTo(this);
            hasRemoved = true;

            if (sPlayerbotAIConfig.HasLog("crop.csv"))
            {
                std::ostringstream out;
                out << farNode->getName() << ",";
                out << getName() << ",";
                WorldPosition().printWKT({*farNode->getPosition(), *getPosition()}, out, 1);
                out << std::fixed;

                sPlayerbotAIConfig.Log("crop.csv", out.str().c_str());
            }
        }
    }

    return hasRemoved;

}

void TravelNode::print([[maybe_unused]] bool printFailed)
{
    uint32 mapSize = getNodeMap(true).size();

    std::ostringstream out;
    std::string name = getName();
    name.erase(std::remove(name.begin(), name.end(), '\"'), name.end());
    out << name.c_str() << ",";
    out << std::fixed << std::setprecision(2);
    point.printWKT(out);
    out << getZ() << ",";
    out << getO() << ",";
    out << (isImportant() ? 1 : 0) << ",";
    out << mapSize;

    sPlayerbotAIConfig.Log("travelNodes.csv", out.str().c_str());

    std::vector<WorldPosition> ppath;

    for (auto& endNode : TravelNodeMap::instance().getNodes())
    {
        if (endNode == this)
            continue;

        if (!hasPathTo(endNode))
            continue;

        TravelNodePath* path = getPathTo(endNode);

        if (!hasLinkTo(endNode) && urand(0, 20) && !printFailed)
            continue;

        ppath = path->GetPath();

        if (ppath.size() < 2 && hasLinkTo(endNode))
        {
            ppath.push_back(point);
            ppath.push_back(*endNode->getPosition());
        }

        if (ppath.size() > 1)
        {
            std::ostringstream out;

            uint32 pathType = static_cast<uint32>(path->getPathType());
            if (!hasLinkTo(endNode))
                pathType = 0;
            else if (!path->getComplete())
                pathType = 0;

            out << pathType << ",";
            out << std::fixed << std::setprecision(2);
            point.printWKT(ppath, out, 1);
            out << path->getPathObject() << ",";
            out << path->getDistance() << ",";
            out << path->getCost() << ",";
            out << (path->getComplete() ? 0 : 1) << ",";
            out << std::to_string(path->getMaxLevelCreature()[0]) << ",";
            out << std::to_string(path->getMaxLevelCreature()[1]) << ",";
            out << std::to_string(path->getMaxLevelCreature()[2]);

            sPlayerbotAIConfig.Log("travelPaths.csv", out.str().c_str());
        }
    }
}

static bool IsStubThroughGround(WorldPosition a, WorldPosition b)
{
    WorldPosition upper = a.GetPositionZ() >= b.GetPositionZ() ? a : b;
    WorldPosition lower = a.GetPositionZ() >= b.GetPositionZ() ? b : a;
    Map* map = upper.getMap();
    if (!map)
        return false;

    float const drop = upper.GetPositionZ() - lower.GetPositionZ();
    float const ground = map->GetHeight(PHASEMASK_NORMAL, lower.GetPositionX(), lower.GetPositionY(),
                                        upper.GetPositionZ() + 2.0f, true, drop + 5.0f);
    if (ground > INVALID_HEIGHT && ground > lower.GetPositionZ() + 3.0f)
        return true;

    return !map->isInLineOfSight(upper.GetPositionX(), upper.GetPositionY(), upper.GetPositionZ() + 2.0f,
                                 lower.GetPositionX(), lower.GetPositionY(), lower.GetPositionZ() + 2.0f,
                                 PHASEMASK_NORMAL, LINEOFSIGHT_CHECK_VMAP, VMAP::ModelIgnoreFlags::Nothing);
}

// Returns true when a path is a navmesh artifact that no player can walk: very long segment
// jumps, straight lines without a mesh, near-vertical steps, stubs through the ground, or dark water.
bool TravelPath::IsPathCheating(std::vector<WorldPosition> const& rawPath, float endpointDistance, std::string* reason)
{
    if (rawPath.empty())
        return false;

    auto const fail = [reason](char const* guard, size_t index, WorldPosition const& a, WorldPosition const& b)
    {
        if (reason)
            *reason = Acore::StringFormat("{} seg {} ({:.1f} {:.1f} {:.1f})->({:.1f} {:.1f} {:.1f}) len {:.1f}", guard,
                                          index, a.GetPositionX(), a.GetPositionY(), a.GetPositionZ(), b.GetPositionX(),
                                          b.GetPositionY(), b.GetPositionZ(),
                                          a.GetExactDist(b.GetPositionX(), b.GetPositionY(), b.GetPositionZ()));
        return true;
    };

    // First, remove duplicate points that follow each other. With a doubled endpoint,
    // Guard 2 measures a zero-length end stub and does not find the real one.
    std::vector<WorldPosition> path;
    path.reserve(rawPath.size());
    for (WorldPosition const& p : rawPath)
        if (path.empty() || path.back().GetMapId() != p.GetMapId() ||
            path.back().GetPositionX() != p.GetPositionX() ||
            path.back().GetPositionY() != p.GetPositionY() ||
            path.back().GetPositionZ() != p.GetPositionZ())
            path.push_back(p);

    // Walk paths have a point at each 4y. A longer segment is a false jump, not a string pull.
    constexpr float MAX_WALK_SEGMENT = 50.0f;
    for (size_t i = 1; i < path.size(); ++i)
        if (path[i - 1].GetMapId() == path[i].GetMapId() &&
            path[i - 1].distance(path[i]) > MAX_WALK_SEGMENT)
            return fail("jump", i, path[i - 1], path[i]);

    // Interior mesh segments are shorter than 8y (p99 7.5y). A longer one is a straight-line fallback.
    // The end segments only join the raw node positions to the mesh.
    constexpr float MAX_INTERIOR_SEGMENT = 10.0f;
    for (size_t i = 2; i + 1 < path.size(); ++i)
        if (path[i - 1].GetMapId() == path[i].GetMapId() && path[i - 1].distance(path[i]) > MAX_INTERIOR_SEGMENT)
            return fail("interior", i, path[i - 1], path[i]);

    // Guard 1: a 2-point path longer than 5y shows that the navmesh failed. It is a
    // straight line through all obstacles between A and B.
    if (path.size() == 2 && endpointDistance > 5.0f)
        return fail("twopoint", 1, path[0], path[1]);

    // End segments that join a node to the mesh are often steep with no risk. They fail the path only
    // for a short path, a step longer than 5y, or a slope that continues into the mesh.
    if (path.size() > 2)
    {
        auto const isSteep = [](WorldPosition const& a, WorldPosition const& b)
        {
            float vDist = std::fabs(a.GetPositionZ() - b.GetPositionZ());
            float hDist = a.GetExactDist2d(b.GetPositionX(), b.GetPositionY());
            return vDist > 10.0f && (hDist == 0.0f || vDist / hDist > 2.0f);
        };

        constexpr float MAX_STUB_RUN = 5.0f;

        if (isSteep(path.front(), path[1]))
        {
            float stubRun = path.front().GetExactDist2d(path[1].GetPositionX(), path[1].GetPositionY());
            if (path.size() <= 3 || stubRun > MAX_STUB_RUN || isSteep(path[1], path[2]))
                return fail("steepstart", 1, path.front(), path[1]);

            if (IsStubThroughGround(path.front(), path[1]))
                return fail("buriedstart", 1, path.front(), path[1]);
        }

        WorldPosition const& c = path.back();
        WorldPosition const& d = path[path.size() - 2];
        if (isSteep(c, d))
        {
            float stubRun = c.GetExactDist2d(d.GetPositionX(), d.GetPositionY());
            if (path.size() <= 3 || stubRun > MAX_STUB_RUN || isSteep(d, path[path.size() - 3]))
                return fail("steepend", path.size() - 1, d, c);

            if (IsStubThroughGround(d, c))
                return fail("buriedend", path.size() - 1, d, c);
        }
    }
    for (size_t i = 0; i < path.size(); ++i)
        if (path[i].isDarkWater())
            return fail("darkwater", i, path[i], path[i]);

    return false;
}

bool TravelPath::cutTo(PathNodePoint point, bool including)
{
    auto it = std::find(fullPath.begin(), fullPath.end(), point);

    if (it == fullPath.end())
        return false;

    auto cutIt = including ? std::next(it) : it;
    fullPath.erase(fullPath.begin(), cutIt);
    return true;
}

bool TravelPath::shouldMoveToNextPoint(WorldPosition startPos,
                                       std::vector<PathNodePoint>::iterator beg,
                                       std::vector<PathNodePoint>::iterator ed,
                                       std::vector<PathNodePoint>::iterator p,
                                       float& moveDist, float maxDist)
{
    if (p == ed)
        return false;

    auto nextP = std::next(p);
    if (nextP == ed)
        return false;

    // Stop at a pair of adjacent area-trigger points with the same entry. The second point
    // is the teleport exit where the bot must arrive. Do not skip it.
    if (p->type == PathNodeType::NODE_AREA_TRIGGER &&
        nextP->type == PathNodeType::NODE_AREA_TRIGGER &&
        p->entry == nextP->entry)
        return false;

    // Do the same for a static-portal pair.
    if (p->type == PathNodeType::NODE_STATIC_PORTAL &&
        nextP->type == PathNodeType::NODE_STATIC_PORTAL &&
        p->entry == nextP->entry)
        return false;

    // Stop before a transport boarding node.
    if (nextP->type == PathNodeType::NODE_TRANSPORT && nextP->entry)
        return false;

    // On a transport: move to the disembark side.
    if (p->type == PathNodeType::NODE_TRANSPORT && p->entry)
    {
        // A detour off the transport around a transport segment (rare): skip it.
        if (nextP->type != PathNodeType::NODE_TRANSPORT && p != beg &&
            std::prev(p)->type != PathNodeType::NODE_TRANSPORT)
            return true;
        return false;
    }

    // Stop in a flightpath series.
    if (p->type == PathNodeType::NODE_FLIGHTPATH &&
        nextP->type == PathNodeType::NODE_FLIGHTPATH)
        return false;

    float nextMove = p->point.distance(nextP->point);

    if (p->point.GetMapId() != startPos.GetMapId() ||
        ((moveDist + nextMove > maxDist ||
          startPos.distance(nextP->point) > maxDist) && moveDist > 0))
        return false;

    moveDist += nextMove;
    return true;
}

std::vector<PathNodePoint>::iterator
TravelPath::getNextPoint(WorldPosition startPos, float maxDist, bool onTransport)
{
    float minDist = FLT_MAX;
    auto startP = fullPath.begin();

    if (!onTransport)
    {
        // Find the nearest walkable point on the path (on the same map as the bot).
        for (auto p = fullPath.begin(); p != fullPath.end(); ++p)
        {
            if (p->point.GetMapId() != startPos.GetMapId())
                continue;
            if (!p->isWalkable())
                continue;

            float curDist = p->point.distance(startPos);
            if (curDist <= minDist)
            {
                minDist = curDist;
                startP = p;
            }
        }
    }

    if (startP == fullPath.end())
        return startP;

    float moveDist = startP->point.distance(startPos);

    for (auto p = startP; p != fullPath.end(); ++p)
    {
        if (shouldMoveToNextPoint(startPos, fullPath.begin(), fullPath.end(),
                                  p, moveDist, maxDist))
            continue;

        startP = p;
        break;
    }

    if (startP == fullPath.end() || !startP->isWalkable())
        return startP;

    auto nextP = std::next(startP);
    if (nextP == fullPath.end())
        return startP;

    // If startPos is between startP and nextP, go to nextP.
    float project = startPos.projectOnSegment(startP->point, nextP->point);
    if (project > 0.0f && project < 1.0f)
        return nextP;

    return startP;
}

bool TravelPath::UpcomingSpecialMovement(Player* bot, float maxDist, bool onTransport)
{
    if (fullPath.empty())
        return false;

    WorldPosition startPos(bot);

    auto startP = getNextPoint(startPos, maxDist, onTransport);
    if (startP == fullPath.end())
        return false;

    auto prevP = startP, nextP = startP;
    if (startP != fullPath.begin())
        prevP = std::prev(prevP);
    if (std::next(nextP) != fullPath.end())
        nextP = std::next(nextP);

    // Area trigger: with an entry, the bot must be in the trigger zone. Without an entry,
    // start when the bot arrives at the point.
    if (startP->type == PathNodeType::NODE_AREA_TRIGGER)
    {
        if (startP->entry)
        {
            // sObjectMgr->GetAreaTrigger gives the trigger data that AC loaded.
            // Thus it is the only necessary check that the trigger exists.
            AreaTrigger const* at = sObjectMgr->GetAreaTrigger(startP->entry);
            if (!at)
                return false;

            if (!bot->IsInAreaTriggerRadius(at, 0.5f))
                return false;
        }

        cutTo(*startP, false);
        return true;
    }

    // Static portal (game-object spellcaster): use it when it is in range.
    if (startP->type == PathNodeType::NODE_STATIC_PORTAL &&
        startPos.distance(startP->point) < INTERACTION_DISTANCE)
    {
        cutTo(*startP, false);
        return true;
    }

    // The range is larger than the interaction distance, because some node points are out of reach.
    if (startP->type == PathNodeType::NODE_FLIGHTPATH)
    {
        float const fmDist = startPos.distance(startP->point);
        Map* map = fmDist < FLIGHT_MASTER_HANDOFF_DISTANCE ? startPos.getMap() : nullptr;
        bool const inSight =
            !map || map->isInLineOfSight(startPos.GetPositionX(), startPos.GetPositionY(),
                                         startPos.GetPositionZ() + 2.0f, startP->point.GetPositionX(),
                                         startP->point.GetPositionY(), startP->point.GetPositionZ() + 2.0f,
                                         PHASEMASK_NORMAL, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
        if (fmDist < FLIGHT_MASTER_HANDOFF_DISTANCE && inSight)
        {
            cutTo(*startP, false);
            return true;
        }
    }

    // The bot always rides the real transport. Off the transport, cut the path to the dock.
    // On the transport, move to the disembark point.
    if (startP->type == PathNodeType::NODE_TRANSPORT)
    {
        uint32 const entry = nextP->entry;

        if (!onTransport)
        {
            // prevP = the dock, startP = the stop point of the transport.
            if (startPos.distance(prevP->point) > TRANSPORT_DOCK_REACHED_DISTANCE)
                return false;

            cutTo(*prevP, false);
            return true;
        }

        // On the transport: walk to the disembark point.
        for (auto p = startP; p != fullPath.end(); ++p)
        {
            if (p->type != PathNodeType::NODE_TRANSPORT ||
                (p->entry && p->entry != entry))
            {
                cutTo(*p, false);
                return true;
            }
        }
    }

    return false;
}

void TravelPath::ClipPath(PlayerbotAI* ai, Unit* mover, bool ignoreEnemyTargets)
{
    if (fullPath.empty())
        return;

    auto startP = getNextPoint(WorldPosition(mover), 0.0f, false);
    if (startP == fullPath.end())
        return;

    // cutTo makes startP invalid. Do not use the iterator after this call.
    cutTo(*startP, false);

    std::vector<std::pair<WorldPosition, float>> threats;
    Player* bot = ai ? ai->GetBot() : nullptr;
    if (bot && ai->GetState() != BOT_STATE_COMBAT && !bot->isDead() && !ignoreEnemyTargets)
    {
        AiObjectContext* context = ai->GetAiObjectContext();
        for (ObjectGuid const& targetGuid : AI_VALUE(GuidVector, "possible targets"))
        {
            if (!targetGuid.IsCreature())
                continue;
            Unit* unit = ai->GetUnit(targetGuid);
            if (!unit || unit->isDead())
                continue;
            if (unit->GetLevel() > mover->GetLevel() + 5)
                continue;
            Creature* cre = unit->ToCreature();
            if (!cre)
                continue;
            if (!cre->IsHostileTo(mover) || !cre->CanCreatureAttack(mover, true) || !unit->IsWithinLOSInMap(mover))
                continue;
            float const range = cre->GetAttackDistance(mover);
            threats.emplace_back(WorldPosition(unit), range * range);
        }
    }

    auto endP = fullPath.end();
    auto prevP = fullPath.begin();
    float const reactSq = sPlayerbotAIConfig.ReactDistance * sPlayerbotAIConfig.ReactDistance;

    for (auto p = fullPath.begin(); p != fullPath.end(); ++p)
    {
        for (auto& threat : threats)
        {
            if (threat.first.sqDistance(p->point) > threat.second)
                continue;

            endP = prevP;
            break;
        }
        if (endP != fullPath.end())
            break;

        // Cut the path at the first point farther than ReactDistance from the start.
        // Such a path makes a loop or goes in the wrong direction.
        if (p->point.sqDistance(fullPath.begin()->point) > reactSq)
            endP = p;
        // A hop that is not walkable (portal, transport, and so on) ends the path.
        else if (!p->isWalkable())
            endP = p;
        // A gap between adjacent points larger than approximately 11y (sqDist 125) is usually bad data.
        else if (p->point.sqDistance(prevP->point) > 125.0f)
            endP = prevP;

        if (endP != fullPath.end())
            break;

        prevP = p;
    }

    if (endP == fullPath.end())
        return;

    fullPath.erase(std::next(endP), fullPath.end());
}

void TravelPath::surfaceSnapWaypoints(WorldPosition endPos)
{
    if (fullPath.empty())
        return;
    // Only for the same map and a destination that is not underwater. If the destination is
    // underwater, the bot must dive. Then do not change the waypoints.
    if (fullPath.front().point.GetMapId() != endPos.GetMapId() ||
        endPos.isUnderWater())
        return;
    for (auto& p : fullPath)
    {
        if (p.point.isUnderWater())
            p.point.setAtWaterSurface();
    }
}

bool TravelPath::makeShortCut(WorldPosition startPos, float maxDist, Unit* bot)
{
    if (fullPath.empty())
        return false;

    float bestDistSq = maxDist * maxDist;
    auto best = fullPath.end();
    auto firstNode = fullPath.end();
    for (auto p = fullPath.begin(); p != fullPath.end(); ++p)
    {
        if (!p->isWalkable())
            break;

        if (p->type == PathNodeType::NODE_PREPATH || p->point.GetMapId() != startPos.GetMapId())
            continue;

        if (firstNode == fullPath.end())
            firstNode = p;

        float const distSq = p->point.sqDistance(startPos);
        if (distSq <= bestDistSq)
        {
            bestDistSq = distSq;
            best = p;
        }
    }

    if (best == fullPath.end())
        return false;

    auto const next = std::next(best);
    if (next != fullPath.end() && next->isWalkable() && startPos.projectOnSegment(best->point, next->point) > 0.0f)
        best = next;

    WorldPosition beginPos = best->point;

    if (best == firstNode || beginPos.distance(firstNode->point) < sPlayerbotAIConfig.TooCloseDistance)
        return false;

    std::vector<PathNodePoint> const newPath(best, fullPath.end());

    // The bot is on (or almost on) the new path. Follow the remaining path.
    if (beginPos.distance(startPos) < sPlayerbotAIConfig.TooCloseDistance)
    {
        fullPath = newPath;
        return true;
    }

    // With nullptr, PathGenerator uses a generic mover, and the bot can be unable to walk the path.
    std::vector<WorldPosition> toPath = startPos.getPathTo(beginPos, bot);

    // The bot cannot reach the new begin position. Follow the complete path.
    if (!beginPos.isPathTo(toPath, sPlayerbotAIConfig.TooCloseDistance))
        return false;

    // Move to the new path and continue.
    fullPath.clear();
    addPath(toPath);
    addPath(newPath);

    return true;
}

std::ostringstream const TravelPath::print()
{
    std::ostringstream out;

    out << sPlayerbotAIConfig.GetTimestampStr();
    out << "+00,"
        << "1,";
    out << std::fixed;

    WorldPosition().printWKT(getPointPath(), out, 1);

    return out;
}

float TravelNodeRoute::getTotalDistance()
{
    if (nodes.size() < 2)
        return 0;

    float totalLength = 0;
    for (uint32 i = 0; i < nodes.size() - 1; i++)
        totalLength += nodes[i]->linkDistanceTo(nodes[i + 1]);

    return totalLength;
}

TravelPath TravelNodeRoute::BuildPath(std::vector<WorldPosition> pathToStart, std::vector<WorldPosition> pathToEnd,
                                      [[maybe_unused]] Unit* bot)
{
    TravelPath travelPath;

    if (!pathToStart.empty())  // From start position to start of path.
        travelPath.addPath(pathToStart, PathNodeType::NODE_PREPATH);

    TravelNode* prevNode = nullptr;
    for (auto& node : nodes)
    {
        if (prevNode)
        {
            TravelNodePath* nodePath = nullptr;
            if (prevNode->hasPathTo(node))  // Get the path to the next node if it exists.
                nodePath = prevNode->getPathTo(node);

            if (!nodePath || !nodePath->getComplete())  // If we can not build a path just try to move to the node.
            {
                travelPath.addPoint(*prevNode->getPosition(), PathNodeType::NODE_NODE);
                prevNode = node;
                continue;
            }

            if (nodePath->getPathType() == TravelNodePathType::areaTrigger)
            {
                travelPath.addPoint(*prevNode->getPosition(), PathNodeType::NODE_AREA_TRIGGER,
                                    nodePath->getPathObject());
                travelPath.addPoint(*node->getPosition(), PathNodeType::NODE_AREA_TRIGGER, nodePath->getPathObject());
            }
            else if (nodePath->getPathType() == TravelNodePathType::staticPortal)
            {
                travelPath.addPoint(*prevNode->getPosition(), PathNodeType::NODE_STATIC_PORTAL,
                                    nodePath->getPathObject());
                travelPath.addPoint(*node->getPosition(), PathNodeType::NODE_STATIC_PORTAL, nodePath->getPathObject());
            }
            else if (nodePath->getPathType() == TravelNodePathType::transport)
            {
                // The executor boards at the first NODE_TRANSPORT point and disembarks at the last.
                travelPath.addPath(nodePath->GetPath(), PathNodeType::NODE_TRANSPORT, nodePath->getPathObject());
            }
            else if (nodePath->getPathType() == TravelNodePathType::flightPath)
            {
                // Add the full taxi waypoint route, for the same reason as the transport.
                travelPath.addPath(nodePath->GetPath(), PathNodeType::NODE_FLIGHTPATH, nodePath->getPathObject());
            }
            else
            {
                std::vector<WorldPosition> path = nodePath->GetPath();

                if (path.size() > 1 &&
                    node != nodes.back())  // Remove the last point since that will also be the start of the next path.
                    path.pop_back();

                if (path.size() > 1 && prevNode->isPortal() &&
                    nodePath->getPathType() != TravelNodePathType::areaTrigger &&
                    nodePath->getPathType() != TravelNodePathType::staticPortal)
                    path.erase(path.begin());

                if (path.size() > 1 && prevNode->isTransport() &&
                    nodePath->getPathType() != TravelNodePathType::transport)
                    path.erase(path.begin());

                travelPath.addPath(path, PathNodeType::NODE_PATH);
            }
        }
        prevNode = node;
    }

    if (!pathToEnd.empty())
        travelPath.addPath(pathToEnd, PathNodeType::NODE_PATH);

    return travelPath;
}

std::ostringstream const TravelNodeRoute::print()
{
    std::ostringstream out;

    out << sPlayerbotAIConfig.GetTimestampStr();
    out << "+00"
        << ",0,"
        << "\"LINESTRING(";

    for (auto& node : nodes)
    {
        out << std::fixed << node->getPosition()->getDisplayX() << " " << node->getPosition()->getDisplayY() << ",";
    }

    out << ")\"";

    return out;
}

TravelNode* TravelNodeMap::addNode(WorldPosition pos, std::string const preferedName, bool isImportant,
                                   bool checkDuplicate, [[maybe_unused]] bool transport,
                                   [[maybe_unused]] uint32 transportId)
{
    TravelNode* newNode;

    if (checkDuplicate)
    {
        newNode = getNode(pos, nullptr, 5.0f);
        if (newNode)
            return newNode;
    }

    std::string finalName = preferedName;

    if (!isImportant)
    {
        std::regex last_num("[[:digit:]]+$");
        finalName = std::regex_replace(finalName, last_num, "");
        uint32 nameCount = 1;

        for (auto& node : getNodes())
        {
            if (node->getName().find(preferedName + std::to_string(nameCount)) != std::string::npos)
                nameCount++;
        }

        if (nameCount)
            finalName += std::to_string(nameCount);
    }

    newNode = new TravelNode(pos, finalName, isImportant);

    _nodes.push_back(newNode);

    return newNode;
}

void TravelNodeMap::removeNode(TravelNode* node)
{
    node->removeLinkTo(nullptr, true);

    for (auto& tnode : _nodes)
    {
        if (tnode == node)
        {
            delete tnode;
            tnode = nullptr;
        }
    }

    _nodes.erase(std::remove(_nodes.begin(), _nodes.end(), nullptr), _nodes.end());
}

std::vector<TravelNode*> TravelNodeMap::getNodes(WorldPosition pos, float range)
{
    std::vector<TravelNode*> retVec;

    for (auto& node : _nodes)
    {
        if (node->GetMapId() == pos.GetMapId())
            if (range == -1 || node->getDistance(pos) <= range)
                retVec.push_back(node);
    }

    std::sort(retVec.begin(), retVec.end(),
              [pos](TravelNode* i, TravelNode* j)
              { return i->getPosition()->distance(pos) < j->getPosition()->distance(pos); });

    return retVec;
}

TravelNode* TravelNodeMap::getNode(WorldPosition pos, [[maybe_unused]] std::vector<WorldPosition>& ppath, Unit* bot,
                                   float range)
{
    if (bot && !bot->GetMap())
        return nullptr;

    uint32 c = 0;

    std::vector<TravelNode*> nodes = TravelNodeMap::instance().getNodes(pos, range);
    for (auto& node : nodes)
    {
        if (!bot || pos.canPathTo(*node->getPosition(), bot))
            return node;

        c++;

        if (c > 5)  // Max 5 attempts
            break;
    }

    return nullptr;
}

uint32 TravelNodeMap::TravelBudgetFor(Player* bot)
{
    if (!bot)
        return 0;

    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    if (!botAI)
        return bot->GetMoney();

    AiObjectContext* context = botAI->GetAiObjectContext();

    if (AI_VALUE(LastMovement&, "last movement").flightRefusedUntil > time(nullptr))
        return 0;

    if (botAI->HasCheat(BotCheatMask::gold))
        return CHEAT_GOLD_BUDGET;
    uint32 budget = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::travel);
    bool const isLeader = botAI->GetGroupLeader() == bot;
    for (ObjectGuid guid : AI_VALUE(GuidVector, "group members"))
    {
        Player* player = ObjectAccessor::FindPlayer(guid);
        if (!player)
            continue;
        if (!isLeader && player != bot)
            continue;
        if (!botAI->IsSafe(player))
        {
            budget = 0;
            continue;
        }
        if (!GET_PLAYERBOT_AI(player))
            continue;
        budget = std::min(budget, PAI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::travel));
    }

    return budget;
}

TravelNodeRoute TravelNodeMap::GetNodeRoute(TravelNode* start, TravelNode* goal,
    Player* bot, uint32 searchBudget, int64 presetGold, bool* budgetExhausted)
{
    float botSpeed = bot ? bot->GetSpeed(MOVE_RUN) : 7.0f;

    if (start == goal)
        return TravelNodeRoute();

    // Enables the exit at the map seam in the main loop below.
    bool const crossMap = start->GetMapId() != goal->GetMapId();

    // Basic A* algorithm
    std::unordered_map<TravelNode*, TravelNodeStub> m_stubs;

    TravelNodeStub* startStub = &m_stubs.insert(std::make_pair(start, TravelNodeStub(start))).first->second;

    TravelNodeStub* currentNode = nullptr;
    TravelNodeStub* childNode = nullptr;
    float f = 0.f;
    float g = 0.f;
    float h = 0.f;

    std::vector<std::pair<float, TravelNodeStub*>> open;

    startStub->currentGold = presetGold >= 0 ? (uint32)presetGold : TravelBudgetFor(bot);

    if (!start->hasRouteTo(goal))
        return TravelNodeRoute();

    auto heapComp = [](std::pair<float, TravelNodeStub*> const& i, std::pair<float, TravelNodeStub*> const& j)
    { return i.first > j.first; };

    uint32 expansions = 0;

    open.emplace_back(startStub->totalCost, startStub);
    startStub->open = true;

    while (!open.empty())
    {
        std::pop_heap(open.begin(), open.end(), heapComp);
        float const poppedCost = open.back().first;
        currentNode = open.back().second;
        open.pop_back();

        if (currentNode->closed || poppedCost > currentNode->totalCost)
            continue;

        currentNode->open = false;
        currentNode->closed = true;
        expansions++;

        // For a goal on a different map, stop at the first walkable node on that map. The bot plans
        // again after the crossing.
        if (currentNode->dataNode == goal ||
            (crossMap && currentNode->dataNode->GetMapId() == goal->GetMapId() && currentNode->dataNode->isWalking()))
        {
            TravelNodeStub* parent = currentNode->parent;

            std::vector<TravelNode*> path;
            path.push_back(currentNode->dataNode);

            while (parent != nullptr)
            {
                path.push_back(parent->dataNode);
                parent = parent->parent;
            }

            reverse(path.begin(), path.end());
            return TravelNodeRoute(path);
        }

        // The budget is used up. Return an empty route, the same as no route. Callers
        // handle an empty route. The bot does not walk a partial route.
        if (searchBudget > 0 && expansions >= searchBudget)
        {
            LOG_DEBUG("playerbots",
                      "[TravelFail] A* search budget ({}) exhausted routing {} -> {}, treating as no route",
                      searchBudget, start->getName(), goal->getName());
            if (budgetExhausted)
                *budgetExhausted = true;
            return TravelNodeRoute();
        }

        for (auto const& link : *currentNode->dataNode->getLinks())  // for each successor n' of n
        {
            TravelNode* linkNode = link.first;
            float linkCost = link.second->getCost(bot, currentNode->currentGold);

            if (linkCost <= 0)
                continue;

            childNode = &m_stubs.insert(std::make_pair(linkNode, TravelNodeStub(linkNode))).first->second;
            g = currentNode->costFromStart + linkCost;  // the cost from the start + the cost between the two nodes
            if ((childNode->open || childNode->closed) &&
                childNode->costFromStart <= g)  // n' is already open or closed with a lower cost g(n')
                continue;             // consider next successor

            h = TravelMgr::instance().fastMapTransDistance(*childNode->dataNode->getPosition(), *goal->getPosition()) /
                botSpeed;
            f = g + h; // Calculate f(n').
            childNode->totalCost = f;
            childNode->costFromStart = g;
            childNode->heuristic = h;
            childNode->parent = currentNode;

            if (bot)
                childNode->currentGold = currentNode->currentGold - link.second->getPrice();

            childNode->closed = false;
            childNode->open = true;
            open.emplace_back(f, childNode);
            std::push_heap(open.begin(), open.end(), heapComp);
        }
    }

    return TravelNodeRoute();
}

TravelNodeRoute TravelNodeMap::FindRouteNearestNodes(WorldPosition startPos, WorldPosition endPos,
                                            std::vector<WorldPosition>& startPath, Player* bot)
{
    if (_nodes.empty() || !bot)
        return TravelNodeRoute();

    constexpr uint32 K = 3;
    if (_nodes.size() < K)
        return TravelNodeRoute();

    // Make one copy of the node list. Find the nearest K nodes for the start and for the end.
    std::vector<TravelNode*> nodesCopy = this->_nodes;

    // nth_element is O(n). It puts the nearest K nodes first (not sorted).
    std::nth_element(nodesCopy.begin(), nodesCopy.begin() + K, nodesCopy.end(),
                     [startPos](TravelNode* i, TravelNode* j) { return i->fDist(startPos) < j->fDist(startPos); });
    // Sort only the nearest K nodes.
    std::sort(nodesCopy.begin(), nodesCopy.begin() + K,
              [startPos](TravelNode* i, TravelNode* j) { return i->fDist(startPos) < j->fDist(startPos); });

    // Save the nearest K start nodes before the vector is used again for the end nodes.
    std::array<TravelNode*, K> startNodes;
    std::copy_n(nodesCopy.begin(), K, startNodes.begin());

    std::nth_element(nodesCopy.begin(), nodesCopy.begin() + K, nodesCopy.end(),
                     [endPos](TravelNode* i, TravelNode* j) { return i->fDist(endPos) < j->fDist(endPos); });
    std::sort(nodesCopy.begin(), nodesCopy.begin() + K,
              [endPos](TravelNode* i, TravelNode* j) { return i->fDist(endPos) < j->fDist(endPos); });

    std::array<TravelNode*, K> endNodes;
    std::copy_n(nodesCopy.begin(), K, endNodes.begin());

    // Try the combinations of these K nodes.
    uint32 startI = 0, endI = 0;
    while (startI < K && endI < K)
    {
        TravelNode* startNode = startNodes[startI];
        TravelNode* endNode = endNodes[endI];

        WorldPosition startNodePosition = *startNode->getPosition();

        TravelNodeRoute route = GetNodeRoute(startNode, endNode, bot);

        if (!route.isEmpty())
        {
            // Use mmap pathfinding to check if the bot can walk to this start node.
            if (startNodePosition.GetMapId() == bot->GetMapId())
            {
                PathGenerator path(bot);
                path.CalculatePath(startNodePosition.GetPositionX(), startNodePosition.GetPositionY(),
                                   startNodePosition.GetPositionZ());
                PathType type = path.GetPathType();
                bool reachable = !(type & ~(PATHFIND_NORMAL | PATHFIND_INCOMPLETE | PATHFIND_FARFROMPOLY));

                if (reachable)
                {
                    startPath = {startPos, startNodePosition};
                    return route;
                }
            }
            startI++;
        }

        // Try a different end node.
        endI++;

        // Cycle to a different start-node if needed.
        if (endI > startI + 1)
        {
            startI++;
            endI = 0;
        }
    }

    return TravelNodeRoute();
}

WorldPosition TravelNodeMap::GetTransportDock(WorldPosition const& shipPos, uint32 entry, float maxDist, bool level)
{
    std::shared_lock<std::shared_timed_mutex> guard(m_nMapMtx, std::try_to_lock);
    if (!guard.owns_lock())
        return WorldPosition();

    TravelNode* best = nullptr;
    float bestDist = maxDist;
    for (TravelNode* node : _nodes)
    {
        WorldPosition const* pos = node->getPosition();
        if (pos->GetMapId() != shipPos.GetMapId())
            continue;

        float const dist = level ? pos->GetExactDist(&shipPos) : pos->GetExactDist2d(&shipPos);
        if (dist >= bestDist)
            continue;

        bool onRoute = false;
        bool boards = false;
        for (auto const& [to, link] : *node->getLinks())
        {
            if (link->getPathType() != TravelNodePathType::transport)
                continue;

            if (link->getPathObject() == entry)
            {
                onRoute = true;
                break;
            }

            if (link->getPathObject())
                continue;

            for (auto const& toLink : *to->getLinks())
                if (toLink.second->getPathType() == TravelNodePathType::transport &&
                    toLink.second->getPathObject() == entry)
                    boards = true;
        }

        if (boards && !onRoute)
        {
            best = node;
            bestDist = dist;
        }
    }

    return best ? *best->getPosition() : WorldPosition();
}

TravelPath TravelNodeMap::GetFullPath(WorldPosition botPos,
    WorldPosition destination, Unit* bot)
{
    TravelPath path;

    // A failed short probe keeps its waypoints in beginPath. The code below uses them again.
    std::vector<WorldPosition> beginPath;
    if (sPlayerbotAIConfig.TravelNodeProbeSteps > 0 &&
        botPos.GetMapId() == destination.GetMapId() &&
        botPos.distance(destination) <= sPlayerbotAIConfig.TravelNodeDirectDistance)
    {
        beginPath = destination.getPathFromPath({botPos}, bot,
                                                sPlayerbotAIConfig.TravelNodeProbeSteps);
        if (destination.isPathTo(beginPath, sPlayerbotAIConfig.SpellDistance))
            return TravelPath(beginPath);
    }

    std::shared_lock<std::shared_timed_mutex> guard(m_nMapMtx, std::try_to_lock);
    if (!guard.owns_lock())
        return path;

    Player* const player = bot ? bot->ToPlayer() : nullptr;

    // If the bot is on a transport, use the first valid route immediately. Do not check the
    // ground, because the transport controls the position.
    uint32 transportEntry = 0;
    if (bot && bot->GetTransport())
        transportEntry = bot->GetTransport()->GetEntry();

    // Select the K nearest candidate nodes (3D distance) for the two ends. Scan the full map.
    // A zone filter does not find nodes immediately on the other side of a zone boundary.
    constexpr uint32 K = 5;
    auto pickKNearest = [&](WorldPosition pos) -> std::vector<TravelNode*>
    {
        std::vector<TravelNode*> candidates;
        for (TravelNode* n : _nodes)
            if (n && n->getPosition()->GetMapId() == pos.GetMapId())
                candidates.push_back(n);
        if (candidates.empty())
            return {};
        uint32 const n = std::min<uint32>(K, (uint32)candidates.size());
        std::partial_sort(candidates.begin(), candidates.begin() + n, candidates.end(),
                          [pos](TravelNode* i, TravelNode* j)
                          { return i->getPosition()->sqDistance(pos) < j->getPosition()->sqDistance(pos); });
        candidates.resize(n);
        return candidates;
    };

    std::vector<TravelNode*> startCandidates = pickKNearest(botPos);
    std::vector<TravelNode*> endCandidates = pickKNearest(destination);

    if (startCandidates.empty() || endCandidates.empty())
    {
        LOG_DEBUG("playerbots",
                  "[TravelFail] no node candidates: startMap {} ({}) endMap {} ({})",
                  botPos.GetMapId(), startCandidates.size(),
                  destination.GetMapId(), endCandidates.size());
        return path;  // empty
    }

    // Try the candidate pairs. Check each end with real mmap paths, and record the failures,
    // so that the code tests a bad node only one time.
    std::vector<TravelNode*> badStartNodes, badEndNodes;
    int64 const travelGold = (int64)TravelBudgetFor(player);
    uint32 rejectedEnd = 0, noComponent = 0, emptyRoute = 0, unreachableStart = 0;

    for (TravelNode* e : endCandidates)
    {
        if (std::find(badEndNodes.begin(), badEndNodes.end(), e) != badEndNodes.end())
            continue;
        if (!e)
            continue;
        WorldPosition endNodePos = *e->getPosition();

        // Destinations are often NPCs on high spots or off the mesh. Thus the tolerance is large.
        constexpr float endMaxZ = 25.0f;
        std::vector<WorldPosition> endProbe;
        bool endPathOk = false;
        // Pathfinding on the navmesh of a different map races the update thread of that map.
        if (endNodePos.GetMapId() == destination.GetMapId() &&
            bot && bot->GetMapId() == destination.GetMapId())
        {
            endProbe = endNodePos.getPathTo(destination, bot);
            endPathOk = destination.isPathTo(endProbe, sPlayerbotAIConfig.SpellDistance, endMaxZ);
        }
        else
        {
            // Deferred or on a different map: the endNode is the approach target. The bot
            // calculates the exact last leg locally when it arrives.
            endProbe = {endNodePos, destination};
            endPathOk = true;
        }

        if (!endPathOk)
        {
            ++rejectedEnd;
            badEndNodes.push_back(e);
            continue;
        }

        for (TravelNode* s : startCandidates)
        {
            if (std::find(badStartNodes.begin(), badStartNodes.end(), s) != badStartNodes.end())
                continue;
            if (!s || s == e)
                continue;
            if (!s->hasRouteTo(e))
            {
                ++noComponent;
                continue;
            }

            WorldPosition startNodePos = *s->getPosition();

            // A* on the graph.
            bool budgetExhausted = false;
            TravelNodeRoute route = GetNodeRoute(s, e, player, SEARCH_BUDGET_DEFAULT, travelGold, &budgetExhausted);
            if (route.isEmpty())
            {
                ++emptyRoute;
                if (budgetExhausted)
                    badStartNodes.push_back(s);
                continue;
            }

            // If A* stopped at a map seam (the route does not end at e), do not add the probe
            // for e. Use only the destination. The bot makes a new plan after the map crossing.
            std::vector<WorldPosition> const finalLeg =
                route.getNodes().back() == e ? endProbe : std::vector<WorldPosition>{destination};

            // On a transport: skip the ground check and accept the route.
            if (transportEntry)
            {
                path = route.BuildPath({botPos}, finalLeg, bot);
                return path;
            }

            // Check that the bot can walk to the start node. When possible, use the waypoints
            // of the earlier probe again, and do not run mmap again.
            float const maxStartDistance = s->isTransport() ? 20.0f : INTERACTION_DISTANCE;
            std::vector<WorldPosition> pathToStart = beginPath;
            bool startPathOk = !pathToStart.empty() &&
                startNodePos.cropPathTo(pathToStart, maxStartDistance);

            if (!startPathOk && bot && botPos.GetMapId() == startNodePos.GetMapId())
            {
                pathToStart = botPos.getPathTo(startNodePos, bot);
                // 25y vertical tolerance: in areas with many levels, the node can be some
                // yards above or below the mesh level of the bot.
                startPathOk = startNodePos.isPathTo(pathToStart, maxStartDistance, 25.0f);
            }

            if (!startPathOk)
            {
                ++unreachableStart;
                badStartNodes.push_back(s);
                continue;
            }

            // The two ends are valid. Build and return the path, and keep pathToStart to use it again.
            beginPath = pathToStart;
            path = route.BuildPath(pathToStart, finalLeg, bot);
            return path;
        }
    }

    LOG_DEBUG("playerbots",
              "[TravelFail] {} no graph route map {} ({:.0f},{:.0f},{:.0f}) -> map {}: {} start / {} end candidates, "
              "rejected: end {}, no component {}, empty route {}, unreachable start {}",
              bot ? bot->GetName() : "?", botPos.GetMapId(), botPos.GetPositionX(), botPos.GetPositionY(),
              botPos.GetPositionZ(), destination.GetMapId(), startCandidates.size(), endCandidates.size(), rejectedEnd,
              noComponent, emptyRoute, unreachableStart);

    // Fallback when the graph gave no usable route: try a direct chain of mmap probes on the
    // map of the bot (step budget: Playerbots.TravelNodeProbeSteps, 0 = off).
    if (sPlayerbotAIConfig.TravelNodeProbeSteps > 0 &&
        botPos.GetMapId() == destination.GetMapId())
    {
        std::vector<WorldPosition> direct =
            destination.getPathFromPath({botPos}, bot, sPlayerbotAIConfig.TravelNodeProbeSteps);
        if (destination.isPathTo(direct, sPlayerbotAIConfig.SpellDistance))
            return TravelPath(direct);

        // The bot plans again while it advances, so partial legs make a chain across a long journey.
        float const remaining = direct.empty() ? -1.0f : destination.distance(direct.back());
        if (direct.size() > 1 &&
            remaining + 10.0f < destination.distance(botPos))
        {
            LOG_DEBUG("playerbots",
                      "[TravelFail] no graph route map {} — partial probe: {} pts, {:.0f}y remaining of {:.0f}y",
                      botPos.GetMapId(), direct.size(), remaining, destination.distance(botPos));
            return TravelPath(direct);
        }

        LOG_DEBUG("playerbots",
                  "[TravelFail] no graph route map {} and probe made no progress ({} pts, {:.0f}y to dest)",
                  botPos.GetMapId(), direct.size(), destination.distance(botPos));
    }
    else if (botPos.GetMapId() == destination.GetMapId())
        LOG_DEBUG("playerbots",
                  "[TravelFail] no graph route map {} (probe fallback disabled), {:.0f}y to dest",
                  botPos.GetMapId(), destination.distance(botPos));

    return path;  // empty
}

void TravelNodeMap::generateNpcNodes()
{
    std::unordered_map<uint32, std::pair<CreatureTemplate const*, WorldPosition>> bossMap;

    for (auto& creatureData : WorldPosition().getCreaturesNear())
    {
        WorldPosition guidP(creatureData->mapid, creatureData->posX, creatureData->posY, creatureData->posZ,
                            creatureData->orientation);

        CreatureTemplate const* cInfo = sObjectMgr->GetCreatureTemplate(creatureData->id);
        if (!cInfo)
            continue;

        uint32 flagMask = UNIT_NPC_FLAG_INNKEEPER | UNIT_NPC_FLAG_FLIGHTMASTER | UNIT_NPC_FLAG_SPIRITHEALER |
                          UNIT_NPC_FLAG_SPIRITGUIDE;

        if (cInfo->npcflag & flagMask)
        {
            std::string nodeName = guidP.getAreaName(false);

            if (cInfo->npcflag & UNIT_NPC_FLAG_INNKEEPER)
                nodeName += " innkeeper";
            else if (cInfo->npcflag & UNIT_NPC_FLAG_FLIGHTMASTER)
                nodeName += " flightMaster";
            else if (cInfo->npcflag & UNIT_NPC_FLAG_SPIRITHEALER)
                nodeName += " spirithealer";
            else if (cInfo->npcflag & UNIT_NPC_FLAG_SPIRITGUIDE)
                nodeName += " spiritguide";

            TravelNodeMap::instance().addNode(guidP, nodeName, true, true);
        }
        else if (cInfo->rank == 3)
        {
            std::string const nodeName = cInfo->Name;

            TravelNodeMap::instance().addNode(guidP, nodeName, true, true);
        }
        else if (cInfo->rank == 1 && !guidP.isOverworld())
        {
            if (bossMap.find(cInfo->Entry) == bossMap.end())
                bossMap[cInfo->Entry] = std::make_pair(cInfo, guidP);
            else if (bossMap[cInfo->Entry].second)
                bossMap[cInfo->Entry] = std::make_pair(nullptr, GuidPosition());
        }
    }

    for (auto boss : bossMap)
    {
        WorldPosition guidP = boss.second.second;
        if (!guidP)
            continue;

        CreatureTemplate const* cInfo = boss.second.first;
        if (!cInfo)
            continue;

        std::string const nodeName = cInfo->Name;

        TravelNodeMap::instance().addNode(guidP, nodeName, true, true);
    }
}

void TravelNodeMap::generateStartNodes()
{
    std::map<uint8, std::string> startNames;
    startNames[RACE_HUMAN] = "Human";
    startNames[RACE_ORC] = "Orc and Troll";
    startNames[RACE_DWARF] = "Dwarf and Gnome";
    startNames[RACE_NIGHTELF] = "Night Elf";
    startNames[RACE_UNDEAD_PLAYER] = "Undead";
    startNames[RACE_TAUREN] = "Tauren";
    startNames[RACE_GNOME] = "Dwarf and Gnome";
    startNames[RACE_TROLL] = "Orc and Troll";

    for (uint32 i = 0; i < sRaceMgr->GetMaxRaces(); i++)
    {
        for (uint32 j = 0; j < MAX_CLASSES; j++)
        {
            PlayerInfo const* info = sObjectMgr->GetPlayerInfo(i, j);

            if (!info)
                continue;

            WorldPosition pos(info->mapId, info->positionX, info->positionY, info->positionZ, info->orientation);

            std::string const nodeName = startNames[i] + " start";

            TravelNodeMap::instance().addNode(pos, nodeName, true, true);

            break;
        }
    }
}

void TravelNodeMap::generateAreaTriggerNodes()
{
    // Entrance nodes
    for (auto const& itr : sObjectMgr->GetAllAreaTriggerTeleports())
    {
        AreaTriggerTeleport const& atEntry = itr.second;
        AreaTrigger const* at = sObjectMgr->GetAreaTrigger(itr.first);
        if (!at)
            continue;

        WorldPosition inPos = WorldPosition(at->map, at->x, at->y, at->z, at->orientation);
        WorldPosition outPos = WorldPosition(atEntry.target_mapId, atEntry.target_X, atEntry.target_Y, atEntry.target_Z,
                                             atEntry.target_Orientation);

        std::string nodeName;
        if (!outPos.isOverworld())
            nodeName = outPos.getAreaName(false) + " entrance";
        else if (!inPos.isOverworld())
            nodeName = inPos.getAreaName(false) + " exit";
        else
            nodeName = inPos.getAreaName(false) + " portal";

        TravelNodeMap::instance().addNode(inPos, nodeName, true, true);
    }

    // Exit nodes and area-trigger links
    for (auto const& itr : sObjectMgr->GetAllAreaTriggerTeleports())
    {
        AreaTriggerTeleport const& atEntry = itr.second;
        AreaTrigger const* at = sObjectMgr->GetAreaTrigger(itr.first);
        if (!at)
            continue;

        WorldPosition inPos = WorldPosition(at->map, at->x, at->y, at->z, at->orientation);
        WorldPosition outPos = WorldPosition(atEntry.target_mapId, atEntry.target_X, atEntry.target_Y, atEntry.target_Z,
                                             atEntry.target_Orientation);

        std::string nodeName;
        if (!outPos.isOverworld())
            nodeName = outPos.getAreaName(false) + " entrance";
        else if (!inPos.isOverworld())
            nodeName = inPos.getAreaName(false) + " exit";
        else
            nodeName = inPos.getAreaName(false) + " portal";

        TravelNode* outNode = TravelNodeMap::instance().addNode(outPos, nodeName, true, true);
        TravelNode* inNode = TravelNodeMap::instance().getNode(inPos, nullptr, 5.0f);

        if (outNode && inNode)
        {
            TravelNodePath travelPath(0.1f, 3.0f, (uint8)TravelNodePathType::areaTrigger, itr.first, true);
            travelPath.setPath({*inNode->getPosition(), *outNode->getPosition()});
            inNode->setPathTo(outNode, travelPath);

            // Set the structural identity: the entrance gets the trigger id, and the
            // destination gets the teleport target flag (the DB does not save the flags).
            inNode->setAreaTriggerId(itr.first);
            outNode->setAreaTriggerTarget(true);
        }
    }
}

// For a boat that moors over open water. The ground under its stop is the sea floor, and the pier is a WMO.
bool TravelNodeMap::FindPierWaitPoint(Map* map, WorldPosition stop, float maxRise, WorldPosition& waitPoint)
{
    constexpr uint32 BEARINGS = 32;
    constexpr float PROBE_STEP = 2.0f;
    constexpr float PIER_INSET = 3.0f;
    constexpr float MAX_WAIT_DISTANCE = 35.0f;  // The boarding distance of MovementAction
    constexpr float MAX_WAIT_DROP = 10.0f;

    dtNavMesh const* navMesh = map->GetMapCollisionData().GetMMapData().GetNavMesh();
    dtNavMeshQuery const* query = map->GetMapCollisionData().GetMMapData().GetNavMeshQuery();
    if (!navMesh || !query)
        return false;

    // Pier edges, pilings, and railings are dry, but they are off the navmesh, and a bot cannot path there.
    // Thus a sample counts only on the ground mesh, and the point moves onto the mesh.
    auto const standAt = [&](float angle, float d, WorldPosition& pos)
    {
        float const x = stop.GetPositionX() + std::cos(angle) * d;
        float const y = stop.GetPositionY() + std::sin(angle) * d;
        map->EnsureGridCreated(Acore::ComputeGridCoord(x, y));
        float const z = map->GetHeight(x, y, stop.GetPositionZ() + maxRise, true, 40.0f);
        if (z <= INVALID_HEIGHT || z < stop.GetPositionZ() - MAX_WAIT_DROP)
            return false;

        WorldPosition surface(stop.GetMapId(), x, y, z);
        if (surface.isInWater())
            return false;

        // The Detour axes are (y, z, x).
        float const point[3] = {y, z, x};
        float const extents[3] = {1.0f, 3.0f, 1.0f};
        float nearest[3];
        dtQueryFilter const filter;
        dtPolyRef polyRef = 0;
        unsigned char area = 0;
        if (!dtStatusSucceed(query->findNearestPoly(point, extents, &filter, &polyRef, nearest)) || !polyRef ||
            !dtStatusSucceed(navMesh->getPolyArea(polyRef, &area)) || area != NAV_GROUND)
            return false;

        pos = WorldPosition(stop.GetMapId(), nearest[2], nearest[0], nearest[1]);
        return true;
    };

    for (float d = PROBE_STEP; d <= MAX_WAIT_DISTANCE; d += PROBE_STEP)
    {
        for (uint32 bearing = 0; bearing < BEARINGS; ++bearing)
        {
            float const angle = bearing * 2.0f * float(M_PI) / BEARINGS;
            WorldPosition edge;
            if (!standAt(angle, d, edge))
                continue;

            WorldPosition inset;
            waitPoint = standAt(angle, std::min(d + PIER_INSET, MAX_WAIT_DISTANCE), inset) ? inset : edge;
            return true;
        }
    }

    return false;
}

void TravelNodeMap::makeDockNode(TravelNode* node, WorldPosition exitPos, std::string const dockName)
{
    WorldPosition const deckPos = exitPos;

    // Put the exit position on the sampled ground height. If the ground height is not
    // available, use the raw offset position.
    if (Map* map = exitPos.getMap())
    {
        // The generation at boot runs before these grids load. Without terrain, the height
        // sample fails, and the water check below gives an incorrect result.
        map->EnsureGridCreated(Acore::ComputeGridCoord(exitPos.GetPositionX(), exitPos.GetPositionY()));

        float const gh = map->GetHeight(exitPos.GetPositionX(), exitPos.GetPositionY(),
                                        exitPos.GetPositionZ() + 5.0f, true, 50.0f);
        if (gh > INVALID_HEIGHT)
            exitPos.setZ(gh);

        // Ship stops are in the middle of the harbor, so the point on the ground is the sea floor. Thus
        // wait on the pier. A stop with no pier in the boarding range keeps the position on the ground.
        if (exitPos.isInWater())
            FindPierWaitPoint(map, *node->getPosition(), 15.0f, exitPos);
        else if (dockName == "dock" && deckPos.GetPositionZ() - exitPos.GetPositionZ() > 5.0f)
            FindPierWaitPoint(map, deckPos, 3.0f, exitPos);
    }

    // A manual node named "<ship node name><dockName>" replaces the calculated dock. Older generators put
    // docks on the sea floor. Keep a dry copy and remove the wet copies.
    std::string const curatedName = node->getName() + dockName;
    std::vector<TravelNode*> curated;
    for (TravelNode* n : _nodes)
    {
        if (!n || n == node || n->getName() != curatedName)
            continue;
        WorldPosition* const pos = n->getPosition();
        WorldPosition* const stop = node->getPosition();
        if (pos->GetMapId() != stop->GetMapId() ||
            pos->GetExactDist2d(stop->GetPositionX(), stop->GetPositionY()) > 75.0f)
            continue;

        if (Map* map = pos->getMap())
            map->EnsureGridCreated(Acore::ComputeGridCoord(pos->GetPositionX(), pos->GetPositionY()));

        // Elevator stops have the same x/y on all levels. Thus a dry entry belongs to the stop only in 75y.
        // A wet copy is on the sea floor below its ship stop, at any depth.
        if (pos->distance(*stop) > 75.0f && !pos->isInWater())
            continue;

        curated.push_back(n);
    }

    if (!curated.empty())
    {
        WorldPosition const stopPos = *node->getPosition();
        TravelNode* n = nullptr;
        for (TravelNode* c : curated)
        {
            if (c->getPosition()->isInWater())
                continue;
            if (!n || c->getPosition()->distance(stopPos) < n->getPosition()->distance(stopPos))
                n = c;
        }
        if (!n)
            n = curated.front();

        if (n->getPosition()->isInWater() && !exitPos.isInWater())
            n->setPoint(exitPos);

        for (TravelNode* copy : curated)
            if (copy != n && copy->getPosition()->isInWater())
                removeNode(copy);

        WorldPosition dockPos = *n->getPosition();
        WorldPosition nodePos = *node->getPosition();
        TravelNodePath travelPath(dockPos.distance(nodePos), 0.1f, (uint8)TravelNodePathType::transport, 0, true);
        travelPath.setComplete(true);
        travelPath.setPath({dockPos, nodePos});
        n->setPathTo(node, travelPath, true);
        travelPath.setPath({nodePos, dockPos});
        node->setPathTo(n, travelPath, true);
        node->setLinked(true);

        bool walkLinked = false;
        for (auto const& link : *n->getLinks())
        {
            if (link.second->getPathType() == TravelNodePathType::walk)
            {
                walkLinked = true;
                break;
            }
        }

        if (!walkLinked)
            n->setLinked(false);

        return;
    }

    // Add paths only for a new node. If a dock node is already there, use it without changes.
    TravelNode* exitNode = TravelNodeMap::instance().getNode(exitPos, nullptr, 1.0f);
    if (exitNode)
        return;

    exitNode = TravelNodeMap::instance().addNode(exitPos, node->getName() + dockName, true, false);
    if (!exitNode)
        return;

    // Make a complete transport link in the two directions. The path is part of the
    // transport. Thus it is not a walk link, and no prune pass removes it.
    WorldPosition nodePos = *node->getPosition();

    TravelNodePath travelPath(exitPos.distance(nodePos), 0.1f, (uint8)TravelNodePathType::transport, 0, true);
    travelPath.setComplete(true);
    travelPath.setPath({exitPos, nodePos});
    exitNode->setPathTo(node, travelPath, true);

    travelPath.setPath({nodePos, exitPos});
    node->setPathTo(exitNode, travelPath, true);

    // This keeps the transport node out of the walk pass, where it is an unlinked start.
    node->setLinked(true);
}

WorldPosition TravelNodeMap::GetLiftFloor(uint32 entry, WorldPosition const& origin)
{
    for (LiftFloorOffset const& offset : LIFT_FLOOR_OFFSETS)
    {
        if (offset.entry != entry)
            continue;

        float const o = origin.GetOrientation();
        return WorldPosition(origin.GetMapId(), origin.GetPositionX() + std::cos(o) * offset.x - std::sin(o) * offset.y,
                             origin.GetPositionY() + std::sin(o) * offset.x + std::cos(o) * offset.y,
                             origin.GetPositionZ() + offset.z, o);
    }

    return origin;
}

bool TravelNodeMap::IsLiftDecoration(uint32 entry)
{
    return std::find(LIFT_DECORATIONS.begin(), LIFT_DECORATIONS.end(), entry) != LIFT_DECORATIONS.end();
}

void TravelNodeMap::generateTransportNodes()
{
    std::unordered_set<uint32> spawnedTransports;
    if (QueryResult result = WorldDatabase.Query("SELECT DISTINCT entry FROM transports"))
    {
        do
        {
            spawnedTransports.insert(result->Fetch()[0].Get<uint32>());
        } while (result->NextRow());
    }

    for (auto const& itr : *sObjectMgr->GetGameObjectTemplates())
    {
        uint32 const entry = itr.first;
        GameObjectTemplate const* data = &itr.second;
        if (!data || (data->type != GAMEOBJECT_TYPE_TRANSPORT && data->type != GAMEOBJECT_TYPE_MO_TRANSPORT))
            continue;

        if (data->displayId == DISPLAY_ID_PLUNGER || IsLiftDecoration(entry) ||
            std::find(QUEST_SHIPS.begin(), QUEST_SHIPS.end(), entry) != QUEST_SHIPS.end())
            continue;

        uint32 pathId = data->moTransport.taxiPathId;
        if (pathId >= sTaxiPathNodesByPath.size())
            continue;

        TaxiPathNodeList const& path = sTaxiPathNodesByPath[pathId];

        std::vector<WorldPosition> ppath;
        TravelNode* prevNode = nullptr;

        if (path.empty())
        {
            // Elevators and trams have no taxi path. The positions come from the keyframes of
            // the transport animation, rotated and moved to the location of each spawned GO.
            TransportAnimation const* animation = sTransportMgr->GetTransportAnimInfo(entry);
            if (!animation)
                continue;

            TransportPathContainer const& aPath = animation->Path;

            std::vector<GameObjectData const*> spawns;
            for (auto const& [guid, goData] : sObjectMgr->GetAllGOData())
                if (goData.id == entry)
                    spawns.push_back(&goData);

            for (GameObjectData const* goData : spawns)
            {
                prevNode = nullptr;
                WorldPosition basePos(goData->mapid, goData->posX, goData->posY, goData->posZ, goData->orientation);
                WorldPosition lPos = WorldPosition();
                uint32 timeStart = 0;
                TravelNode* firstNode = nullptr;
                uint32 firstTime = 0;

                for (auto const& kf : aPath)
                {
                    TransportAnimationEntry const* p = kf.second;

                    float const o = basePos.GetOrientation();
                    float const dx = std::cos(o) * p->X - std::sin(o) * p->Y;
                    float const dy = std::sin(o) * p->X + std::cos(o) * p->Y;

                    WorldPosition pos = GetLiftFloor(
                        entry, WorldPosition(basePos.GetMapId(), basePos.GetPositionX() + dx,
                                             basePos.GetPositionY() + dy, basePos.GetPositionZ() + p->Z, o));

                    if (prevNode)
                        ppath.push_back(pos);

                    // A keyframe at the same position as the previous keyframe is a
                    // stop (the elevator pauses there).
                    if (pos.distance(lPos) == 0)
                    {
                        TravelNode* node =
                            TravelNodeMap::instance().addNode(pos, data->name, true, true, true, entry);

                        WorldPosition exitPos = pos;

                        if (data->displayId == DISPLAY_ID_SUBWAY)
                            exitPos.setZ(exitPos.GetPositionZ() - 10.0f);
                        if (data->displayId == DISPLAY_ID_VATOR)
                            exitPos.setZ(exitPos.GetPositionZ() - 1.25f);
                        if (data->displayId == DISPLAY_ID_UNDERVATOR)
                            exitPos.setZ(exitPos.GetPositionZ() - 0.46f);

                        makeDockNode(node, exitPos, "entry");

                        if (!prevNode)
                        {
                            ppath.push_back(pos);
                            timeStart = p->TimeSeg;
                            firstNode = node;
                            firstTime = p->TimeSeg;
                        }
                        else
                        {
                            float const totalTime = (p->TimeSeg - timeStart) / 1000.0f;

                            TravelNodePath travelPath(0.1f, totalTime, (uint8)TravelNodePathType::transport, entry,
                                                      true);
                            travelPath.setPath(ppath);
                            prevNode->setPathTo(node, travelPath);
                            ppath.clear();
                            ppath.push_back(pos);
                            timeStart = p->TimeSeg;
                        }

                        prevNode = node;
                    }

                    lPos = pos;
                }

                if (prevNode && firstNode && prevNode != firstNode)
                {
                    ppath.push_back(*firstNode->getPosition());
                    float const totalTime = (animation->TotalTime - timeStart + firstTime) / 1000.0f;
                    TravelNodePath travelPath(0.1f, totalTime, (uint8)TravelNodePathType::transport, entry, true);
                    travelPath.setPath(ppath);
                    prevNode->setPathTo(firstNode, travelPath);
                }

                ppath.clear();
            }
        }
        else if (spawnedTransports.count(entry))  // Boats and zeppelins (transports with a taxi path)
        {
            // Go through the path and connect the stop locations.
            for (auto& p : path)
            {
                WorldPosition pos = WorldPosition(p->mapid, p->x, p->y, p->z, 0);

                if (prevNode)
                    ppath.push_back(pos);

                if (p->delay > 0)
                {
                    TravelNode* node = TravelNodeMap::instance().addNode(pos, data->name, true, true, true, entry);

                    WorldPosition exitPos = pos;

                    if (data->displayId == DISPLAY_ID_BOAT)
                        exitPos.setZ(exitPos.GetPositionZ() + 6.0f);
                    else if (data->displayId == DISPLAY_ID_ZEPPELIN)
                        exitPos.setZ(exitPos.GetPositionZ() - 17.0f);
                    else if (data->displayId == DISPLAY_ID_MOONSPRAY)
                        exitPos.setZ(exitPos.GetPositionZ() + 4.88f);

                    makeDockNode(node, exitPos, "dock");

                    if (!prevNode)
                    {
                        ppath.push_back(pos);
                    }
                    else
                    {
                        TravelNodePath travelPath(0.1f, 0.0, (uint8)TravelNodePathType::transport, entry, true);
                        travelPath.setPath(ppath);
                        travelPath.SetTransportRideCost(entry);
                        prevNode->setPathTo(node, travelPath);
                        ppath.clear();
                        ppath.push_back(pos);
                    }

                    prevNode = node;
                }
            }

            if (prevNode)
            {
                // Continue from the start to the first stop, and connect it to the end.
                for (auto& p : path)
                {
                    WorldPosition pos = WorldPosition(p->mapid, p->x, p->y, p->z, 0);
                    ppath.push_back(pos);

                    if (p->delay > 0)
                    {
                        TravelNode* node = TravelNodeMap::instance().getNode(pos, nullptr, 5.0f);

                        if (node && node != prevNode)
                        {
                            TravelNodePath travelPath(0.1f, 0.0, (uint8)TravelNodePathType::transport, entry, true);
                            travelPath.setPath(ppath);
                            travelPath.SetTransportRideCost(entry);
                            prevNode->setPathTo(node, travelPath);
                        }
                    }
                }
            }
        }
        ppath.clear();
    }
}

void TravelNodeMap::generatePortalNodes()
{
    // Static portals are spellcaster GameObjects with a spell that teleports the user.
    // Each one becomes a one-way staticPortal link from the GO spawn to the destination.
    for (GameObjectData const* goData : WorldPosition().getGameObjectsNear(0, 0))
    {
        GameObjectTemplate const* data = sObjectMgr->GetGameObjectTemplate(goData->id);
        if (!data || data->type != GAMEOBJECT_TYPE_SPELLCASTER)
            continue;

        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(data->spellcaster.spellId);
        if (!spellInfo)
            continue;

        // Follow one level of triggered spells.
        if (spellInfo->Effects[EFFECT_0].TriggerSpell)
            if (SpellInfo const* triggered = sSpellMgr->GetSpellInfo(spellInfo->Effects[EFFECT_0].TriggerSpell))
                spellInfo = triggered;

        uint8 teleIndex = MAX_SPELL_EFFECTS;
        for (uint8 i = EFFECT_0; i < MAX_SPELL_EFFECTS; ++i)
        {
            if (spellInfo->Effects[i].Effect == SPELL_EFFECT_TELEPORT_UNITS)
            {
                teleIndex = i;
                break;
            }
        }

        if (teleIndex == MAX_SPELL_EFFECTS)
            continue;

        SpellTargetPosition const* pos = sSpellMgr->GetSpellTargetPosition(spellInfo->Id, SpellEffIndex(teleIndex));
        if (!pos)
            continue;

        WorldPosition inPos(goData->mapid, goData->posX, goData->posY, goData->posZ, goData->orientation);
        WorldPosition outPos(pos->target_mapId, pos->target_X, pos->target_Y, pos->target_Z,
                             pos->target_Orientation);

        TravelNode* inNode = TravelNodeMap::instance().addNode(inPos, data->name, true, true);
        TravelNode* outNode = TravelNodeMap::instance().addNode(outPos, data->name, true, true);

        if (!inNode || !outNode || inNode == outNode)
            continue;

        TravelNodePath travelPath(0.1f, 3.0f, (uint8)TravelNodePathType::staticPortal, goData->id, true);
        travelPath.setPath({*inNode->getPosition(), *outNode->getPosition()});
        inNode->setPathTo(outNode, travelPath);
    }
}

void TravelNodeMap::generateZoneMeanNodes()
{
    // Zone means
    for (auto& loc : TravelMgr::instance().exploreLocs)
    {
        std::vector<WorldPosition*> points;

        for (auto p : loc.second->getPoints(true))
            if (!p->isUnderWater())
                points.push_back(p);

        if (points.empty())
            points = loc.second->getPoints(true);

        WorldPosition pos = WorldPosition(points, WP_MEAN_CENTROID);

        TravelNodeMap::instance().addNode(pos, pos.getAreaName(), true, true, false);
    }
}

void TravelNodeMap::generateNodes()
{
    LOG_INFO("playerbots", "-Generating Start nodes");
    generateStartNodes();
    LOG_INFO("playerbots", "-Generating npc nodes");
    generateNpcNodes();
    LOG_INFO("playerbots", "-Generating area trigger nodes");
    generateAreaTriggerNodes();
    LOG_INFO("playerbots", "-Generating transport nodes");
    generateTransportNodes();
    LOG_INFO("playerbots", "-Generating zone mean nodes");
    generateZoneMeanNodes();
    LOG_INFO("playerbots", "-Generating portal nodes");
    generatePortalNodes();
}

static bool IsDockedTransportStop(TravelNode* node)
{
    bool rides = false;
    bool docked = false;
    for (auto const& link : *node->getLinks())
    {
        if (link.second->getPathType() != TravelNodePathType::transport)
            continue;

        if (link.second->getPathObject())
            rides = true;
        else
            docked = true;
    }

    return rides && docked;
}

void TravelNodeMap::generateWalkPathMap(uint32 mapId)
{
    std::vector<TravelNode*> mapNodes = TravelNodeMap::instance().getNodes(WorldPosition(mapId, 1, 1));

    // The progress totals count only unlinked nodes, which are the real work of this call.
    // (Repeated calls from the helper pass usually add only one new node.)
    uint32 total = 0;
    for (auto& n : mapNodes)
        if (n && !n->isLinked())
            ++total;

    uint32 processed = 0;

    for (auto& startNode : mapNodes)
    {
        if (startNode->isLinked())
            continue;

        ++processed;

        if (IsDockedTransportStop(startNode))
        {
            startNode->setLinked(true);
            continue;
        }
        WorldPosition* p = startNode->getPosition();
        if (processed % 50 == 0 || processed == total)
            LOG_INFO("playerbots", "-- walkpaths: map {} {}/{}", mapId, processed, total);

        // Write the log before the inner loop. Then a hang in BuildPath shows
        // this exact node.
        LOG_DEBUG("playerbots", "-- walkpaths: map {} {}/{} start | node ({:.0f},{:.0f},{:.0f})",
                 mapId, processed, total,
                 p->GetPositionX(), p->GetPositionY(), p->GetPositionZ());

        for (auto& endNode : TravelNodeMap::instance().getNodes(*startNode->getPosition(), 2000.0f))
        {
            if ((endNode->isTransport() && endNode->isLinked()) || IsDockedTransportStop(endNode))
                continue;

            if (startNode == endNode)
                continue;

            if (startNode->hasCompletePathTo(endNode))
                continue;

            if (startNode->GetMapId() != endNode->GetMapId())
                continue;

            startNode->BuildPath(endNode, nullptr, false);
        }

        startNode->setLinked(true);

        LOG_DEBUG("playerbots", "-- walkpaths: map {} {}/{} done | got {} links",
                 mapId, processed, total, (uint32)startNode->getLinks()->size());
    }
}

void TravelNodeMap::generateWalkPaths()
{
    std::map<uint32, bool> nodeMaps;

    for (auto& startNode : TravelNodeMap::instance().getNodes())
        nodeMaps[startNode->GetMapId()] = true;

    LOG_INFO("playerbots", "-- walkpaths: linking across {} map(s)", (uint32)nodeMaps.size());

    for (auto& map : nodeMaps)
        generateWalkPathMap(map.first);

    LOG_INFO("playerbots", ">> Generated paths for {} nodes.",
             TravelNodeMap::instance().getNodes().size());
}

void TravelNodeMap::generateHelperNodes(uint32 mapId)
{
    std::vector<TravelNode*> startNodes = getNodes(WorldPosition(mapId, 1, 1));

    std::vector<std::pair<WorldPosition, std::string>> placesToReach;

    // Find all places that a bot can want to reach.
    for (auto& node : startNodes)
    {
        if (node->isTransport())
            continue;

        if (node->isPortal())
            continue;

        if (node->getRouteSize() > 1000)
            continue;

        placesToReach.push_back(std::make_pair(*node->getPosition(), node->getName()));
    }

    if (placesToReach.empty() || startNodes.empty())
        return;

    for (auto& pos : placesToReach)
    {
        std::vector<TravelNode*> startNodes = getNodes(WorldPosition(mapId, 1, 1));
        // Find the nearest 5 nodes.
        std::partial_sort(startNodes.begin(), startNodes.begin() + std::min(int(startNodes.size()), 5),
                          startNodes.end(),
                          [pos](TravelNode* i, TravelNode* j) { return i->fDist(pos.first) < j->fDist(pos.first); });

        bool found = false;

        for (uint8 i = 0; i < std::min(int(startNodes.size()), 5); i++)
        {
            TravelNode* node = startNodes[i];

            if (node->isTransport())
                continue;

            if (node->isPortal())
                continue;

            if (node->getPosition()->canPathTo(pos.first, nullptr))
                continue;

            TravelNode* otherNode = getNode(pos.first, nullptr, 1.0f);

            if (otherNode && node->hasLinkTo(otherNode))
                continue;

            for (auto& path : *node->getPaths())
            {
                WorldPosition prevPoint;
                for (WorldPosition ppoint : path.second.GetPath())
                {
                    if (prevPoint && ppoint.sqDistance2d(prevPoint) < 100.0f)
                        continue;

                    prevPoint = ppoint;

                    if (!ppoint.canPathTo(pos.first, nullptr))
                        continue;

                    std::string name = node->getName() + " to " + pos.second;
                    addNode(ppoint, name, false, true);
                    found = true;

                    break;
                }

                if (found)
                    break;
            }

            if (found)
            {
                generateWalkPathMap(mapId);
                break;
            }
        }

        if (!found)
        {
            std::string name = pos.second;
            addNode(pos.first, name, false, true);
        }
    }

    for (auto& node : startNodes)
    {
        if (!node->isTransport())
            node->setLinked(false);
    }

    generateWalkPathMap(mapId);
}

void TravelNodeMap::generateHelperNodes()
{
    std::map<uint32, bool> nodeMaps;

    uint32 old = (uint32)TravelNodeMap::instance().getNodes().size();

    for (auto& startNode : TravelNodeMap::instance().getNodes())
        nodeMaps[startNode->GetMapId()] = true;

    uint32 placesToReach = 0;

    for (auto& map : nodeMaps)
    {
        std::vector<TravelNode*> startNodes = getNodes(WorldPosition(map.first, 1, 1));
        // Find all places that a bot can want to reach.
        for (auto& node : startNodes)
        {
            if (node->isTransport())
                continue;

            if (node->isPortal())
                continue;

            if (node->getRouteSize() > 1000)
                continue;

            placesToReach++;
        }
    }

    LOG_INFO("playerbots",
             "-Finding new nodes to reach {} nodes that can currently not be properly reached.",
             placesToReach);

    for (auto& map : nodeMaps)
        generateHelperNodes(map.first);

    LOG_INFO("playerbots", ">> Generated {} helper nodes.",
             (uint32)(TravelNodeMap::instance().getNodes().size() - old));
}

void TravelNodeMap::generateTaxiPaths()
{
    uint32 const totalPaths = sTaxiPathStore.GetNumRows();
    uint32 processed = 0;
    uint32 created = 0;
    LOG_INFO("playerbots", "-- taxi: processing {} taxi paths", totalPaths);

    for (uint32 i = 0; i < totalPaths; ++i)
    {
        // Progress heartbeat: this loop goes through thousands of taxi paths.
        if (++processed % 500 == 0)
            LOG_INFO("playerbots", "-- taxi: {}/{} processed | {} flight links",
                     processed, totalPaths, created);

        TaxiPathEntry const* taxiPath = sTaxiPathStore.LookupEntry(i);

        if (!taxiPath)
            continue;

        TaxiNodesEntry const* startTaxiNode = sTaxiNodesStore.LookupEntry(taxiPath->from);

        if (!startTaxiNode)
            continue;

        TaxiNodesEntry const* endTaxiNode = sTaxiNodesStore.LookupEntry(taxiPath->to);

        if (!endTaxiNode)
            continue;

        TaxiPathNodeList const& nodes = sTaxiPathNodesByPath[taxiPath->ID];

        if (nodes.empty())
            continue;

        WorldPosition startPos(startTaxiNode->map_id, startTaxiNode->x, startTaxiNode->y, startTaxiNode->z);
        WorldPosition endPos(endTaxiNode->map_id, endTaxiNode->x, endTaxiNode->y, endTaxiNode->z);

        TravelNode* startNode = TravelNodeMap::instance().getNode(startPos, nullptr, 15.0f);
        TravelNode* endNode = TravelNodeMap::instance().getNode(endPos, nullptr, 15.0f);

        if (!startNode || !endNode)
            continue;

        std::vector<WorldPosition> ppath;

        for (auto& n : nodes)
            ppath.push_back(WorldPosition(n->mapid, n->x, n->y, n->z, 0.0));

        float totalTime = startPos.getPathLength(ppath) / (4.5f * 8.0f);

        TravelNodePath travelPath(0.1f, totalTime, (uint8)TravelNodePathType::flightPath, i, true);
        travelPath.setPath(ppath);

        // The lookup can find a node that is not a flight master. Use hasLinkTo: failed walk attempts
        // are also in the paths map.
        if (startNode->hasLinkTo(endNode) &&
            startNode->getPathTo(endNode)->getPathType() == TravelNodePathType::walk)
            continue;

        startNode->setPathTo(endNode, travelPath);
        ++created;
    }

    LOG_INFO("playerbots", ">> Generated {} flight links from {} taxi paths.", created, totalPaths);
}

void TravelNodeMap::removeUselessPaths()
{
    PrecomputeReachability();

    uint32 it = 0;
    while (true)
    {
        uint32 rem = 0;
        // Clean up node links
        for (auto& startNode : TravelNodeMap::instance().getNodes())
        {
            if (startNode->cropUselessLinks())
                rem++;
        }

        if (!rem)
            break;

        PrecomputeReachability();

        hasToSave = true;
        it++;

        LOG_INFO("playerbots", "Iteration {}, removed {}", it, rem);
    }
}

uint32 TravelNodeMap::pruneCheatingWalkLinks(std::vector<TravelNode*> const& scanNodes)
{
    uint32 removed = 0;

    for (auto& startNode : scanNodes)
    {
        if (!startNode)
            continue;

        // Collect the links first. removeLinkTo changes the link map of this loop.
        std::vector<TravelNode*> cheats;
        std::vector<std::string> cheatReasons;
        for (auto& link : *startNode->getLinks())
        {
            if (link.second->getPathType() != TravelNodePathType::walk)
                continue;

            // Change only links built during this run. Links from the DB are curated data.
            // A removal is permanent, because no step makes the link again.
            if (!link.second->getBuiltDuringRun())
                continue;

            // Do not prune the walk approach to a structure node. The steep step at an elevator,
            // zeppelin, or portal is the structure itself, not a cheat.
            if (startNode->isStructural() || link.first->isStructural())
                continue;

            float const endDist =
                startNode->getPosition()->distance(link.first->getPosition());
            std::string reason;
            if (TravelPath::IsPathCheating(link.second->GetPath(), endDist, &reason))
            {
                cheats.push_back(link.first);
                cheatReasons.push_back(std::move(reason));
            }
        }

        for (size_t c = 0; c < cheats.size(); ++c)
        {
            TravelNode* endNode = cheats[c];
            WorldPosition* sp = startNode->getPosition();
            WorldPosition* ep = endNode->getPosition();
            // Write the data for each link at DEBUG. removeCheatingPaths logs the total,
            // and cheat.csv keeps the full record.
            LOG_DEBUG("playerbots",
                     "-- prunecheat: dropping walk link '{}' -> '{}' "
                     "(map {} ({:.0f},{:.0f},{:.0f}) -> ({:.0f},{:.0f},{:.0f}))",
                     startNode->getName(), endNode->getName(), startNode->GetMapId(),
                     sp->GetPositionX(), sp->GetPositionY(), sp->GetPositionZ(),
                     ep->GetPositionX(), ep->GetPositionY(), ep->GetPositionZ());

            if (sPlayerbotAIConfig.HasLog("cheat.csv"))
            {
                std::ostringstream out;
                out << "sweep," << startNode->getName() << "," << endNode->getName()
                    << "," << startNode->getPathTo(endNode)->GetPath().size() << ",";
                WorldPosition().printWKT({*sp, *ep}, out, 1);
                out << cheatReasons[c] << ",";
                sPlayerbotAIConfig.Log("cheat.csv", out.str().c_str());
            }

            // Use removePaths=true, so that the stored geometry is also removed, not only the
            // link flag. A path that stays would make the link again in a later pass.
            startNode->removeLinkTo(endNode, true);
            if (!endNode->hasPathTo(startNode) || endNode->getPathTo(startNode)->getBuiltDuringRun())
                endNode->removeLinkTo(startNode, true);
            ++removed;
        }
    }

    return removed;
}

void TravelNodeMap::removeCheatingPaths()
{
    uint32 const removed = pruneCheatingWalkLinks(_nodes);

    if (removed)
        hasToSave = true;

    LOG_INFO("playerbots", ">> Pruned {} cheating walk links from the graph.", removed);
}

void TravelNodeMap::calculatePathCosts()
{
    uint32 const total = (uint32)TravelNodeMap::instance().getNodes().size();
    uint32 processed = 0;
    uint32 costed = 0;

    for (auto& startNode : TravelNodeMap::instance().getNodes())
    {
        ++processed;
        WorldPosition* sp = startNode->getPosition();
        if (processed % 50 == 0 || processed == total)
            LOG_INFO("playerbots", "-- pathcosts: {}/{}", processed, total);

        // Write the log before the cost calculation for the links of this node. Then a
        // hang in calculateCost shows this exact node.
        LOG_DEBUG("playerbots", "-- pathcosts: {}/{} start | map {} node ({:.0f},{:.0f},{:.0f}) {} links",
                 processed, total, startNode->GetMapId(),
                 sp->GetPositionX(), sp->GetPositionY(), sp->GetPositionZ(),
                 (uint32)startNode->getLinks()->size());

        for (auto& path : *startNode->getLinks())
        {
            TravelNodePath* nodePath = path.second;

            if (path.second->getPathType() != TravelNodePathType::walk)
                continue;

            if (nodePath->getCalculated())
                continue;

            nodePath->calculateCost();
            ++costed;
        }
    }

    LOG_INFO("playerbots", ">> Calculated pathcost for {} nodes ({} links costed).", total, costed);
}

void TravelNodeMap::generatePaths()
{
    linkAttemptStats.clear();

    // Only this step makes these links. Run it before generateWalkPaths, which uses isTransport() and isPortal().
    LOG_INFO("playerbots", "-Generating area trigger nodes");
    generateAreaTriggerNodes();
    LOG_INFO("playerbots", "-Generating transport nodes");
    generateTransportNodes();
    LOG_INFO("playerbots", "-Generating portal nodes");
    generatePortalNodes();

    LOG_INFO("playerbots", "-Calculating walkable paths");
    generateWalkPaths();

    LOG_INFO("playerbots", "-Generating helper nodes");
    generateHelperNodes();

    // The cheat sweep must run before removeUselessPaths. The crop removes a link only when an
    // alternate route exists. That route must not use links that the sweep will remove.
    LOG_INFO("playerbots", "-Removing cheating paths");
    removeCheatingPaths();

    // Remove links when a different route already covers them. Without this step, the graph
    // grows to tens of millions of redundant path points.
    LOG_INFO("playerbots", "-Removing useless paths");
    removeUselessPaths();

    LOG_INFO("playerbots", "-Calculating path costs");
    calculatePathCosts();
    LOG_INFO("playerbots", "-Generating taxi paths");
    generateTaxiPaths();

    TravelMgr::instance().ReleasePathingCreatures();
}

void TravelNodeMap::generateAll()
{
    if (_nodes.empty())
        generateNodes();

    generatePaths();
    BuildTaxiRouteCosts();
    hasToSave = true;
    saveNodeStore();

    PrecomputeReachability(true);
    WriteLinkFailReport();

    TravelMgr::instance().loadMapTransfers();
}

void TravelNodeMap::Init()
{
    if (initialized)
        return;
    initialized = true;

    InitTaxiGraph();

    if (!sPlayerbotAIConfig.EnableTravelNodes)
        return;

    LoadNodeStore();
    calcMapOffset();

    // The incremental generation at boot loads the grids and mmap tiles that it needs
    // (TravelMgr::GetPathingCreature). It only makes the boot slower.
    if (hasToFullGen)
    {
        hasToFullGen = false;
        hasToGen = false;
        LOG_ERROR("playerbots",
                  "Travel node store is empty or unreadable; boot-time generation skipped. "
                  "Import the node SQL or run '.playerbots travel generatenode' from the console.");
    }
    else if (hasToGen)
    {
        generatePaths();
        hasToGen = false;
        hasToSave = true;
        saveNodeStore();
    }

    BuildTaxiRouteCosts();

    PrecomputeReachability(true);
    WriteLinkFailReport();

    TravelMgr::instance().loadMapTransfers();
}

void TravelNodeMap::printMap()
{
    if (!sPlayerbotAIConfig.HasLog("travelNodes.csv") && !sPlayerbotAIConfig.HasLog("travelPaths.csv"))
        return;

    printf("\r [Qgis] \r\x3D");
    fflush(stdout);

    sPlayerbotAIConfig.OpenLog("travelNodes.csv", "w");
    sPlayerbotAIConfig.OpenLog("travelPaths.csv", "w");

    std::vector<TravelNode*> anodes = getNodes();

    for (auto& node : anodes)
    {
        node->print(false);
    }
}

void TravelNodeMap::printNodeStore()
{
    std::string const nodeStore = "TravelNodeStore.h";

    if (!sPlayerbotAIConfig.HasLog(nodeStore))
        return;

    printf("\r [Map] \r\x3D");
    fflush(stdout);

    sPlayerbotAIConfig.OpenLog(nodeStore, "w");

    std::unordered_map<TravelNode*, uint32> saveNodes;

    std::vector<TravelNode*> anodes = getNodes();

    sPlayerbotAIConfig.Log(nodeStore, "#pragma once");
    sPlayerbotAIConfig.Log(nodeStore, "#include \"TravelMgr.h\"");
    sPlayerbotAIConfig.Log(nodeStore, "class TravelNodeStore");
    sPlayerbotAIConfig.Log(nodeStore, "    {");
    sPlayerbotAIConfig.Log(nodeStore, "    public:");
    sPlayerbotAIConfig.Log(nodeStore, "    static void loadNodes()");
    sPlayerbotAIConfig.Log(nodeStore, "    {");
    sPlayerbotAIConfig.Log(nodeStore, "        TravelNode** nodes = new TravelNode*[%zu];", anodes.size());

    for (uint32 i = 0; i < anodes.size(); i++)
    {
        TravelNode* node = anodes[i];

        std::ostringstream out;

        std::string name = node->getName();
        name.erase(remove(name.begin(), name.end(), '\"'), name.end());

        //        struct addNode {uint32 node; WorldPosition point; std::string const name; bool isPortal; bool
        //        isTransport; uint32 transportId; };
        out << std::fixed << std::setprecision(2) << "        addNodes.push_back(addNode{" << i << ",";
        out << "WorldPosition(" << node->GetMapId() << ", " << node->getX() << "f, " << node->getY() << "f, "
            << node->getZ() << "f, " << node->getO() << "f),";
        out << "\"" << name << "\"";
        if (node->isTransport())
            out << "," << (node->isTransport() ? "true" : "false") << "," << node->getTransportId();
        out << "});";

        sPlayerbotAIConfig.Log(nodeStore, out.str().c_str());

        saveNodes.insert(std::make_pair(node, i));
    }

    for (uint32 i = 0; i < anodes.size(); i++)
    {
        TravelNode* node = anodes[i];

        for (auto& Link : *node->getLinks())
        {
            std::ostringstream out;

            //        struct linkNode { uint32 node1; uint32 node2; float distance; float extraCost; bool isPortal; bool
            //        isTransport; uint32 maxLevelMob; uint32 maxLevelAlliance; uint32 maxLevelHorde; float
            //        swimDistance; };

            out << std::fixed << std::setprecision(2) << "        linkNodes3.push_back(linkNode3{" << i << ","
                << saveNodes.find(Link.first)->second << ",";
            out << Link.second->print() << "});";

            sPlayerbotAIConfig.Log(nodeStore, out.str().c_str());
        }
    }

    sPlayerbotAIConfig.Log(nodeStore, "    }");
    sPlayerbotAIConfig.Log(nodeStore, "};");

    printf("\r [Done] \r\x3D");
    fflush(stdout);
}

void TravelNodeMap::saveNodeStore()
{
    if (!hasToSave)
        return;

    hasToSave = false;

    constexpr uint32 STMTS_PER_TX = 500;  // The maximum transaction size

    // Phase 1: the deletes, in their own transaction.
    {
        PlayerbotsDatabaseTransaction delTrans = PlayerbotsDatabase.BeginTransaction();
        delTrans->Append(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_TRAVELNODE));
        delTrans->Append(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_TRAVELNODE_LINK));
        delTrans->Append(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_TRAVELNODE_PATH));
        PlayerbotsDatabase.CommitTransaction(delTrans);
    }

    std::unordered_map<TravelNode*, uint32> saveNodes;
    std::vector<TravelNode*> anodes = TravelNodeMap::instance().getNodes();

    // Phase 2: the node inserts, with STMTS_PER_TX statements for each transaction.
    {
        PlayerbotsDatabaseTransaction nodeTrans = PlayerbotsDatabase.BeginTransaction();
        uint32 inTx = 0;
        for (uint32 i = 0; i < anodes.size(); i++)
        {
            TravelNode* node = anodes[i];

            std::string name = node->getName();
            name.erase(remove(name.begin(), name.end(), '\''), name.end());

            PlayerbotsDatabasePreparedStatement* stmt =
                PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_INS_TRAVELNODE);
            stmt->SetData(0, i);
            stmt->SetData(1, name);
            stmt->SetData(2, node->GetMapId());
            stmt->SetData(3, node->getX());
            stmt->SetData(4, node->getY());
            stmt->SetData(5, node->getZ());
            stmt->SetData(6, node->isLinked());
            nodeTrans->Append(stmt);

            saveNodes.insert(std::make_pair(node, i));

            if (++inTx >= STMTS_PER_TX)
            {
                PlayerbotsDatabase.CommitTransaction(nodeTrans);
                nodeTrans = PlayerbotsDatabase.BeginTransaction();
                inTx = 0;
            }
        }
        PlayerbotsDatabase.CommitTransaction(nodeTrans);
    }

    LOG_INFO("playerbots", ">> Saved {} travelNodes.", anodes.size());

    // Phase 3: the link inserts, with STMTS_PER_TX statements for each transaction.
    uint32 paths = 0;
    {
        PlayerbotsDatabaseTransaction linkTrans = PlayerbotsDatabase.BeginTransaction();
        uint32 inTx = 0;
        for (uint32 i = 0; i < anodes.size(); i++)
        {
            TravelNode* node = anodes[i];

            for (auto& link : *node->getLinks())
            {
                TravelNodePath* path = link.second;

                PlayerbotsDatabasePreparedStatement* stmt =
                    PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_INS_TRAVELNODE_LINK);
                stmt->SetData(0, i);
                stmt->SetData(1, saveNodes.find(link.first)->second);
                stmt->SetData(2, static_cast<uint8>(path->getPathType()));
                stmt->SetData(3, path->getPathObject());
                stmt->SetData(4, path->getDistance());
                stmt->SetData(5, path->getSwimDistance());
                stmt->SetData(6, path->getExtraCost());
                stmt->SetData(7, path->getCalculated());
                stmt->SetData(8, path->getMaxLevelCreature()[0]);
                stmt->SetData(9, path->getMaxLevelCreature()[1]);
                stmt->SetData(10, path->getMaxLevelCreature()[2]);
                linkTrans->Append(stmt);

                paths++;

                if (++inTx >= STMTS_PER_TX)
                {
                    PlayerbotsDatabase.CommitTransaction(linkTrans);
                    linkTrans = PlayerbotsDatabase.BeginTransaction();
                    inTx = 0;
                }
            }
        }
        PlayerbotsDatabase.CommitTransaction(linkTrans);
    }

    // Phase 4: the path points. One transaction of 1.5M rows is more than the MySQL limits.
    constexpr uint32 BATCH_SIZE = 500;
    constexpr uint32 BATCHES_PER_COMMIT = 20;  // 20 * 500 = 10000 rows for each transaction
    uint32 points = 0;
    std::ostringstream ss;
    uint32 batchCount = 0;
    uint32 batchesInCurrentTx = 0;
    PlayerbotsDatabaseTransaction pathTrans = PlayerbotsDatabase.BeginTransaction();

    auto flushBatch = [&]()
    {
        if (batchCount == 0)
            return;

        std::string sql = ss.str();
        sql.back() = ';';  // Replace the trailing comma.
        pathTrans->Append(sql.c_str());
        ss.str("");
        ss.clear();
        batchCount = 0;
        batchesInCurrentTx++;
    };

    auto commitIfFull = [&]()
    {
        if (batchesInCurrentTx >= BATCHES_PER_COMMIT)
        {
            PlayerbotsDatabase.CommitTransaction(pathTrans);
            pathTrans = PlayerbotsDatabase.BeginTransaction();
            batchesInCurrentTx = 0;
        }
    };

    for (uint32 i = 0; i < anodes.size(); i++)
    {
        TravelNode* node = anodes[i];

        for (auto& link : *node->getLinks())
        {
            TravelNodePath* path = link.second;
            uint32 toId = saveNodes.find(link.first)->second;
            std::vector<WorldPosition> ppath = path->GetPath();

            for (uint32 j = 0; j < ppath.size(); j++)
            {
                WorldPosition& point = ppath[j];

                if (batchCount == 0)
                    ss << "INSERT INTO `playerbots_travelnode_path` (`node_id`,`to_node_id`,`nr`,`map_id`,`x`,`y`,`z`) "
                          "VALUES ";

                ss << std::fixed << std::setprecision(4)
                   << "(" << i << "," << toId << "," << j << ","
                   << point.GetMapId() << ","
                   << point.GetPositionX() << ","
                   << point.GetPositionY() << ","
                   << point.GetPositionZ() << "),";

                batchCount++;
                points++;

                if (batchCount >= BATCH_SIZE)
                {
                    flushBatch();
                    commitIfFull();
                }
            }
        }
    }

    flushBatch();
    PlayerbotsDatabase.CommitTransaction(pathTrans);

    LOG_INFO("playerbots", ">> Saved {} travelNode Paths, {} points.", paths, points);
    LOG_INFO("playerbots",
             ">> NOTE: writes are queued ASYNC. Run '.server shutdown 1' to flush "
             "the queue; killing the process now will lose pending rows.");
}

void TravelNodeMap::LoadNodeStore()
{
    std::unordered_map<uint32, TravelNode*> saveNodes;

    {
        if (PreparedQueryResult result =
                PlayerbotsDatabase.Query(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_TRAVELNODE)))
        {
            do
            {
                Field* fields = result->Fetch();

                TravelNode* node = addNode(WorldPosition(fields[2].Get<uint32>(), fields[3].Get<float>(),
                                                         fields[4].Get<float>(), fields[5].Get<float>()),
                                           fields[1].Get<std::string>(), true, false);

                if (fields[6].Get<bool>())
                    node->setLinked(true);
                else
                    hasToGen = true;

                saveNodes.insert(std::make_pair(fields[0].Get<uint32>(), node));

            } while (result->NextRow());

            LOG_INFO("playerbots", ">> Loaded {} travelNodes.", saveNodes.size());
        }
        else
        {
            hasToFullGen = true;
            LOG_ERROR("playerbots", ">> Error loading travelNodes.");
        }
    }

    {
        if (PreparedQueryResult result =
                PlayerbotsDatabase.Query(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_TRAVELNODE_LINK)))
        {
            do
            {
                Field* fields = result->Fetch();

                auto startIt = saveNodes.find(fields[0].Get<uint32>());
                auto endIt = saveNodes.find(fields[1].Get<uint32>());

                if (startIt == saveNodes.end() || endIt == saveNodes.end())
                    continue;

                TravelNode* startNode = startIt->second;
                TravelNode* endNode = endIt->second;

                startNode->setPathTo(
                    endNode,
                    TravelNodePath(fields[4].Get<float>(), fields[6].Get<float>(), fields[2].Get<uint8>(),
                                   fields[3].Get<uint32>(), fields[7].Get<bool>(),
                                   {fields[8].Get<uint8>(), fields[9].Get<uint8>(), fields[10].Get<uint8>()},
                                   fields[5].Get<float>()),
                    true);

                if (!fields[7].Get<bool>())
                    hasToGen = true;

            } while (result->NextRow());

            LOG_INFO("playerbots", ">> Loaded {} travelNode paths.", result->GetRowCount());
        }
        else
        {
            LOG_ERROR("playerbots", ">> Error loading travelNode links.");
        }
    }

    {
        if (PreparedQueryResult result =
                PlayerbotsDatabase.Query(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_TRAVELNODE_PATH)))
        {
            TravelNodePath* current = nullptr;
            std::vector<WorldPosition> points;
            do
            {
                Field* fields = result->Fetch();

                auto startIt = saveNodes.find(fields[0].Get<uint32>());
                auto endIt = saveNodes.find(fields[1].Get<uint32>());

                if (startIt == saveNodes.end() || endIt == saveNodes.end())
                    continue;

                TravelNode* startNode = startIt->second;
                TravelNode* endNode = endIt->second;

                if (!startNode->hasPathTo(endNode))
                    continue;

                TravelNodePath* path = startNode->getPathTo(endNode);
                if (path != current)
                {
                    if (current)
                        current->setPath(std::move(points));
                    current = path;
                    points = current->GetPath();
                }

                points.push_back(WorldPosition(fields[3].Get<uint32>(), fields[4].Get<float>(), fields[5].Get<float>(),
                                               fields[6].Get<float>()));

                if (path->getCalculated())
                    path->setComplete(true);

            } while (result->NextRow());

            if (current)
                current->setPath(std::move(points));

            LOG_INFO("playerbots", ">> Loaded {} travelNode paths points.", result->GetRowCount());
        }
        else
        {
            LOG_ERROR("playerbots", ">> Error loading travelNode paths.");
        }
    }

    for (TravelNode* node : _nodes)
        for (auto& [toNode, nodePath] : *node->getPaths())
            if (nodePath.getPathType() == TravelNodePathType::transport)
                nodePath.SetTransportRideCost(nodePath.getPathObject());
}

void TravelNodeMap::calcMapOffset()
{
    mapOffsets.push_back(std::make_pair(0, WorldPosition(0, 0, 0, 0, 0)));
    mapOffsets.push_back(std::make_pair(1, WorldPosition(1, -3680.0, 13670.0, 0, 0)));
    mapOffsets.push_back(std::make_pair(530, WorldPosition(530, 15000.0, -20000.0, 0, 0)));
    mapOffsets.push_back(std::make_pair(571, WorldPosition(571, 10000.0, 5000.0, 0, 0)));

    std::vector<uint32> mapIds;

    for (auto& node : _nodes)
    {
        if (!node->getPosition()->isOverworld())
            if (std::find(mapIds.begin(), mapIds.end(), node->GetMapId()) == mapIds.end())
                mapIds.push_back(node->GetMapId());
    }

    std::sort(mapIds.begin(), mapIds.end());

    std::vector<WorldPosition> min, max;

    for (auto& mapId : mapIds)
    {
        bool doPush = true;
        for (auto& node : _nodes)
        {
            if (node->GetMapId() != mapId)
                continue;

            if (doPush)
            {
                min.push_back(*node->getPosition());
                max.push_back(*node->getPosition());
                doPush = false;
            }
            else
            {
                min.back().setX(std::min(min.back().GetPositionX(), node->getX()));
                min.back().setY(std::min(min.back().GetPositionY(), node->getY()));
                max.back().setX(std::max(max.back().GetPositionX(), node->getX()));
                max.back().setY(std::max(max.back().GetPositionY(), node->getY()));
            }
        }
    }

    WorldPosition curPos = WorldPosition(0, -13000, -13000, 0, 0);
    WorldPosition endPos = WorldPosition(0, 3000, -13000, 0, 0);

    uint32 i = 0;
    float maxY = 0;
    //+X -> -Y
    for (auto& mapId : mapIds)
    {
        mapOffsets.push_back(std::make_pair(
            mapId, WorldPosition(mapId, curPos.GetPositionX() - min[i].GetPositionX(),
                                 curPos.GetPositionY() - max[i].GetPositionY(), 0, 0)));

        maxY = std::max(maxY, (max[i].GetPositionY() - min[i].GetPositionY() + 500));
        curPos.setX(curPos.GetPositionX() + (max[i].GetPositionX() - min[i].GetPositionX() + 500));

        if (curPos.GetPositionX() > endPos.GetPositionX())
        {
            curPos.setY(curPos.GetPositionY() - maxY);
            curPos.setX(-13000);
        }

        i++;
    }
}

WorldPosition TravelNodeMap::getMapOffset(uint32 mapId)
{
    for (auto& offset : mapOffsets)
    {
        if (offset.first == mapId)
            return offset.second;
    }

    return WorldPosition(mapId, 0, 0, 0, 0);
}

// TravelNodeMap taxi graph (BFS-based flight path lookup)
void TravelNodeMap::InitTaxiGraph()
{
    BuildTaxiGraph();
    ComputeAllPaths();
}

std::vector<uint32> TravelNodeMap::FindTaxiPath(uint32 fromNode, uint32 toNode)
{
    if (fromNode == toNode)
        return {};

    TaxiNodesEntry const* startNode = sTaxiNodesStore.LookupEntry(fromNode);
    TaxiNodesEntry const* endNode = sTaxiNodesStore.LookupEntry(toNode);

    if (!startNode || !endNode)
        return {};

    auto cacheItr = taxiPathCache.find(fromNode);
    if (cacheItr == taxiPathCache.end())
        return {};

    auto toNodeItr = cacheItr->second.find(toNode);
    if (toNodeItr == cacheItr->second.end())
        return {};

    return toNodeItr->second;
}

bool TravelNodeMap::HasTaxiPathFrom(uint32 fromNode) const
{
    auto const cacheItr = taxiPathCache.find(fromNode);
    return cacheItr != taxiPathCache.end() && !cacheItr->second.empty();
}

void TravelNodeMap::BuildTaxiRouteCosts()
{
    taxiRouteLengths.clear();

    auto nodeDistance = [](TaxiNodesEntry const* fromNode, TaxiNodesEntry const* endNode) -> float
    {
        if (!fromNode || !endNode || fromNode->map_id != endNode->map_id)
            return 0.0f;
        float const dx = endNode->x - fromNode->x;
        float const dy = endNode->y - fromNode->y;
        float const dz = endNode->z - fromNode->z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    };

    auto addEdge = [this](uint32 from, uint32 to, float length)
    {
        if (length <= 0.0f)
            return;
        uint64 const key = TaxiEdgeKey(from, to);
        auto [itr, inserted] = taxiRouteLengths.emplace(key, length);
        if (!inserted && length < itr->second)
            itr->second = length;
    };

    for (TravelNode* node : _nodes)
    {
        if (!node)
            continue;

        for (auto const& entry : *node->getLinks())
        {
            TravelNodePath* path = entry.second;
            if (!path || path->getPathType() != TravelNodePathType::flightPath || !path->getPathObject())
                continue;

            TaxiPathEntry const* taxiPath = sTaxiPathStore.LookupEntry(path->getPathObject());
            if (!taxiPath)
                continue;

            TaxiNodesEntry const* fromNode = sTaxiNodesStore.LookupEntry(taxiPath->from);
            TaxiNodesEntry const* endNode = sTaxiNodesStore.LookupEntry(taxiPath->to);
            if (!fromNode || !endNode || fromNode->map_id != endNode->map_id)
                continue;

            float length = 0.0f;
            auto const& points = path->GetPath();
            bool sameMap = points.size() >= 2;
            for (size_t i = 1; sameMap && i < points.size(); ++i)
            {
                if (points[i - 1].GetMapId() != points[i].GetMapId())
                {
                    sameMap = false;
                    break;
                }

                float const dx = points[i].GetPositionX() - points[i - 1].GetPositionX();
                float const dy = points[i].GetPositionY() - points[i - 1].GetPositionY();
                float const dz = points[i].GetPositionZ() - points[i - 1].GetPositionZ();
                length += std::sqrt(dx * dx + dy * dy + dz * dz);
            }

            if (!sameMap || length <= 0.0f)
                length = nodeDistance(fromNode, endNode);

            addEdge(taxiPath->from, taxiPath->to, length);
        }
    }

    size_t const graphCount = taxiRouteLengths.size();

    // generateTaxiPaths skips a flight link when a walk link already covers the pair, and pruning
    // can remove links. Fill any missing direct same-map taxi edge from the DBC path data once.
    for (uint32 i = 0; i < sTaxiPathStore.GetNumRows(); ++i)
    {
        TaxiPathEntry const* taxiPath = sTaxiPathStore.LookupEntry(i);
        if (!taxiPath || !taxiPath->to || taxiPath->to == uint32(-1))
            continue;

        uint64 const key = TaxiEdgeKey(taxiPath->from, taxiPath->to);
        if (taxiRouteLengths.find(key) != taxiRouteLengths.end())
            continue;

        TaxiNodesEntry const* fromNode = sTaxiNodesStore.LookupEntry(taxiPath->from);
        TaxiNodesEntry const* endNode = sTaxiNodesStore.LookupEntry(taxiPath->to);
        if (!fromNode || !endNode || fromNode->map_id != endNode->map_id)
            continue;

        float length = 0.0f;
        if (taxiPath->ID < sTaxiPathNodesByPath.size())
        {
            auto const& nodes = sTaxiPathNodesByPath[taxiPath->ID];
            bool sameMap = nodes.size() >= 2;
            for (size_t j = 1; sameMap && j < nodes.size(); ++j)
            {
                TaxiPathNodeEntry const* previous = nodes[j - 1];
                TaxiPathNodeEntry const* current = nodes[j];
                if (!previous || !current || previous->mapid != current->mapid)
                {
                    sameMap = false;
                    break;
                }

                float const dx = current->x - previous->x;
                float const dy = current->y - previous->y;
                float const dz = current->z - previous->z;
                length += std::sqrt(dx * dx + dy * dy + dz * dz);
            }
            if (!sameMap)
                length = 0.0f;
        }

        if (length <= 0.0f)
            length = nodeDistance(fromNode, endNode);
        addEdge(taxiPath->from, taxiPath->to, length);
    }

    LOG_DEBUG("playerbots", ">> Built {} taxi route edge lengths ({} supplemented from DBC).",
              taxiRouteLengths.size(), taxiRouteLengths.size() - graphCount);
}

bool TravelNodeMap::HasTaxiRouteCosts()
{
    std::shared_lock<std::shared_timed_mutex> guard(m_nMapMtx, std::try_to_lock);
    return guard.owns_lock() && !taxiRouteLengths.empty();
}

std::vector<TravelNodeMap::TaxiRoute> TravelNodeMap::GetTaxiRoutesToMap(uint32 fromNode, uint32 mapId)
{
    std::vector<TaxiRoute> routes;
    if (!fromNode || !mapId)
        return routes;

    std::shared_lock<std::shared_timed_mutex> guard(m_nMapMtx, std::try_to_lock);
    if (!guard.owns_lock() || taxiRouteLengths.empty())
        return routes;

    auto fromItr = taxiPathCache.find(fromNode);
    if (fromItr == taxiPathCache.end())
        return routes;

    for (auto const& [toNode, path] : fromItr->second)
    {
        if (path.size() < 2)
            continue;

        TaxiNodesEntry const* destination = sTaxiNodesStore.LookupEntry(toNode);
        if (!destination || destination->map_id != mapId)
            continue;

        TaxiRoute route;
        route.path = path;
        bool complete = true;
        // Quest scoring is same-map only; skip routes that change maps between taxi nodes.
        for (size_t i = 1; i < path.size(); ++i)
        {
            TaxiNodesEntry const* stepFrom = sTaxiNodesStore.LookupEntry(path[i - 1]);
            TaxiNodesEntry const* stepTo = sTaxiNodesStore.LookupEntry(path[i]);
            if (!stepFrom || !stepTo || stepFrom->map_id != stepTo->map_id)
            {
                complete = false;
                break;
            }

            auto lengthItr = taxiRouteLengths.find(TaxiEdgeKey(path[i - 1], path[i]));
            if (lengthItr == taxiRouteLengths.end())
            {
                complete = false;
                break;
            }

            route.length += lengthItr->second;
        }

        if (!complete || route.length <= 0.0f)
            continue;

        routes.push_back(std::move(route));
    }

    return routes;
}

void TravelNodeMap::BuildTaxiGraph()
{
    taxiGraph.clear();
    std::unordered_map<uint32, std::unordered_set<uint32>> tempGraph;
    for (uint32 i = 0; i < sTaxiPathStore.GetNumRows(); ++i)
    {
        TaxiPathEntry const* path = sTaxiPathStore.LookupEntry(i);
        if (!path)
            continue;

        if (path->to == 0 || path->to == uint32(-1))
            continue;

        tempGraph[path->from].insert(path->to);
    }
    for (auto const& [node, neighbors] : tempGraph)
        taxiGraph[node] = std::vector<uint32>(neighbors.begin(), neighbors.end());
}

void TravelNodeMap::ComputeAllPaths()
{
    std::set<uint32> allNodes;
    for (auto const& [source, neighbors] : taxiGraph)
    {
        allNodes.insert(source);
        allNodes.insert(neighbors.begin(), neighbors.end());
    }

    for (uint32 source : allNodes)
    {
        auto parentMap = BFS(source);

        for (uint32 target : allNodes)
        {
            if (source == target)
                continue;

            auto path = BuildPath(source, target, parentMap);
            if (!path.empty())
                taxiPathCache[source][target] = path;
        }
    }
}

std::unordered_map<uint32, uint32> TravelNodeMap::BFS(uint32 fromNode)
{
    std::queue<uint32> workQueue;
    std::unordered_set<uint32> visited;
    std::unordered_map<uint32, uint32> parentMap;

    workQueue.push(fromNode);
    visited.insert(fromNode);
    parentMap[fromNode] = 0;

    while (!workQueue.empty())
    {
        uint32 current = workQueue.front();
        workQueue.pop();

        auto graphItr = taxiGraph.find(current);
        if (graphItr == taxiGraph.end())
            continue;

        for (uint32 next : graphItr->second)
        {
            if (visited.count(next))
                continue;

            visited.insert(next);
            parentMap[next] = current;
            workQueue.push(next);
        }
    }
    return parentMap;
}

std::vector<uint32> TravelNodeMap::BuildPath(uint32 fromNode, uint32 toNode,
                                              std::unordered_map<uint32, uint32> const& parentMap)
{
    if (!parentMap.count(toNode))
        return {}; // unreachable

    std::vector<uint32> path;
    uint32 current = toNode;
    while (current != fromNode)
    {
        path.push_back(current);
        auto it = parentMap.find(current);
        if (it == parentMap.end() || it->second == 0)
            break;
        current = it->second;
    }

    path.push_back(fromNode);
    std::reverse(path.begin(), path.end());
    return path;
}

void TravelNodeMap::logComponentConnectivity()
{
    // The limit of detail lines, so that a graph with many fragments does not fill the log.
    constexpr uint32 MAX_REPORTED_DISCONNECTED_COMPONENTS = 50;

    std::unordered_map<uint32, uint32> sizeById;
    std::unordered_map<uint32, TravelNode*> representativeById;

    uint32 totalNodes = 0;
    for (auto* node : _nodes)
    {
        if (!node)
            continue;

        ++totalNodes;
        uint32 const id = node->getComponentId();
        ++sizeById[id];
        representativeById.try_emplace(id, node);
    }

    if (sizeById.empty())
        return;

    uint32 mainId = 0;
    uint32 mainSize = 0;
    for (auto const& [id, size] : sizeById)
    {
        if (size > mainSize)
        {
            mainSize = size;
            mainId = id;
        }
    }

    if (sizeById.size() == 1)
    {
        LOG_INFO("playerbots", "-- component check: graph is fully connected ({} nodes).", mainSize);
        return;
    }

    LOG_INFO("playerbots",
             "-- component check: {} disconnected components, largest holds {} of {} nodes.",
             sizeById.size(), mainSize, totalNodes);

    uint32 reported = 0;
    for (auto const& [id, size] : sizeById)
    {
        if (id == mainId)
            continue;

        if (reported >= MAX_REPORTED_DISCONNECTED_COMPONENTS)
            continue;

        TravelNode* rep = representativeById[id];
        WorldPosition* pos = rep->getPosition();
        LOG_DEBUG("playerbots",
                 "---- component {}: {} node(s), representative '{}' (map {}, {:.1f},{:.1f},{:.1f})",
                 id, size, rep->getName(), rep->GetMapId(),
                 pos->GetPositionX(), pos->GetPositionY(), pos->GetPositionZ());
        ++reported;
    }

    uint32 const remaining = static_cast<uint32>(sizeById.size()) - 1 - reported;
    if (remaining > 0)
        LOG_DEBUG("playerbots", "---- {} further disconnected component(s) not listed.", remaining);
}

uint32 TravelNodeMap::WriteLinkFailReport()
{
    if (!sPlayerbotAIConfig.HasLog("linkfail.csv"))
        return 0;

    std::unordered_map<uint32, uint32> sizeById;
    for (TravelNode* node : _nodes)
        if (node)
            ++sizeById[node->getComponentId()];

    uint32 mainId = 0;
    uint32 mainSize = 0;
    for (auto const& [id, size] : sizeById)
    {
        if (size > mainSize)
        {
            mainSize = size;
            mainId = id;
        }
    }

    sPlayerbotAIConfig.Log("linkfail.csv",
                           "name,map,x,y,z,links,walkLinks,componentSize,inMain,meshH,meshV,attempts,accepted,"
                           "noPath,shortEnd,rejected,reasons,bestTarget,bestGap,bestDz");

    uint32 rows = 0;
    uint32 noLinks = 0;
    uint32 outside = 0;
    for (TravelNode* node : _nodes)
    {
        if (!node)
            continue;

        uint32 walkLinks = 0;
        for (auto const& link : *node->getLinks())
            if (link.second->getPathType() == TravelNodePathType::walk)
                ++walkLinks;

        uint32 const links = static_cast<uint32>(node->getLinks()->size());
        bool const inMain = node->getComponentId() == mainId;
        if (inMain && links)
            continue;

        noLinks += links ? 0 : 1;
        outside += inMain ? 0 : 1;

        WorldPosition* pos = node->getPosition();
        float meshH = -1.0f, meshV = 0.0f;
        if (!pos->GetNavMeshOffset(TravelMgr::instance().GetPathingCreature(node->GetMapId()), meshH, meshV))
            meshH = -1.0f;

        LinkAttemptStats stats;
        if (auto it = linkAttemptStats.find(node); it != linkAttemptStats.end())
            stats = it->second;

        std::string reasons;
        for (auto const& [reason, count] : stats.reasons)
            reasons += (reasons.empty() ? "" : ";") + reason + ":" + std::to_string(count);

        sPlayerbotAIConfig.Log(
            "linkfail.csv", "%s",
            Acore::StringFormat(
                "{},{},{:.1f},{:.1f},{:.1f},{},{},{},{},{:.1f},{:.1f},{},{},{},{},{},{},{},{:.1f},{:.1f}",
                CsvQuote(node->getName()), node->GetMapId(), pos->GetPositionX(), pos->GetPositionY(),
                pos->GetPositionZ(), links, walkLinks, sizeById[node->getComponentId()], inMain ? 1 : 0, meshH, meshV,
                stats.attempts, stats.accepted, stats.noPath, stats.shortEnd, stats.rejected, reasons,
                CsvQuote(stats.bestTarget), stats.bestGap, stats.bestDz)
                .c_str());
        ++rows;
    }

    TravelMgr::instance().ReleasePathingCreatures();

    LOG_INFO("playerbots", ">> linkfail.csv: {} nodes without links, {} outside the main component ({} nodes).",
             noLinks, outside, mainSize);
    return rows;
}

namespace
{
std::string DescribePathType(uint32 type)
{
    static std::pair<uint32, char const*> const NAMES[] = {{PATHFIND_NORMAL, "normal"},
                                                           {PATHFIND_SHORTCUT, "shortcut"},
                                                           {PATHFIND_INCOMPLETE, "incomplete"},
                                                           {PATHFIND_NOPATH, "nopath"},
                                                           {PATHFIND_NOT_USING_PATH, "notusingpath"},
                                                           {PATHFIND_SHORT, "short"},
                                                           {PATHFIND_FARFROMPOLY_START, "farfrompoly_start"},
                                                           {PATHFIND_FARFROMPOLY_END, "farfrompoly_end"}};

    std::string out;
    for (auto const& [flag, name] : NAMES)
        if (type & flag)
            out += (out.empty() ? "" : "|") + std::string(name);

    return out.empty() ? "blank" : out;
}

std::string DescribeNavMeshOffset(WorldPosition pos, Unit* unit)
{
    float horizontal = 0.0f, vertical = 0.0f;
    if (!pos.GetNavMeshOffset(unit, horizontal, vertical))
        return "no navmesh polygon is within 10 y across and 60 y up or down";

    return Acore::StringFormat("nearest navmesh polygon {:.1f} y across, {:+.1f} y {}", horizontal, vertical,
                               vertical >= 0.0f ? "up" : "down");
}
}  // namespace

std::vector<std::string> TravelNodeMap::DescribeLinkProbe(TravelNode* from, WorldPosition fromPos, TravelNode* to)
{
    std::vector<std::string> lines;
    WorldPosition startPos = from ? *from->getPosition() : fromPos;
    WorldPosition* endPos = to->getPosition();

    if (startPos.GetMapId() != endPos->GetMapId())
    {
        lines.push_back(Acore::StringFormat("Start (map {}) and target (map {}) are on different maps.",
                                            startPos.GetMapId(), endPos->GetMapId()));
        return lines;
    }

    Unit* unit = TravelMgr::instance().GetPathingCreature(endPos->GetMapId());

    lines.push_back(Acore::StringFormat("From {} ({:.1f}, {:.1f}, {:.1f}): {}", from ? from->getName() : "position",
                                        startPos.GetPositionX(), startPos.GetPositionY(), startPos.GetPositionZ(),
                                        DescribeNavMeshOffset(startPos, unit)));
    lines.push_back(Acore::StringFormat("To {} ({:.1f}, {:.1f}, {:.1f}): {}", to->getName(), endPos->GetPositionX(),
                                        endPos->GetPositionY(), endPos->GetPositionZ(),
                                        DescribeNavMeshOffset(*endPos, unit)));

    LinkProbeResult result;
    TravelNode::ProbeLink(from, {startPos}, to, nullptr, result);

    WorldPosition const& fe = result.forwardEnd;
    lines.push_back(Acore::StringFormat("Probe: {} step(s), stopped: {}, last path type {:#04x} ({}), {} point(s)",
                                        result.probe.steps, PathProbeStopName(result.probe.stop),
                                        result.probe.lastPathType, DescribePathType(result.probe.lastPathType),
                                        result.forwardSize));
    lines.push_back(Acore::StringFormat("Forward end ({:.1f}, {:.1f}, {:.1f}): {:.1f} y across, {:+.1f} y high from "
                                        "the target; reached: {}",
                                        fe.GetPositionX(), fe.GetPositionY(), fe.GetPositionZ(),
                                        fe.GetExactDist2d(endPos), fe.GetPositionZ() - endPos->GetPositionZ(),
                                        result.reached ? "yes" : "no"));
    lines.push_back(Acore::StringFormat("Bridge to a structural node: {}", result.bridged ? "added" : "no"));
    lines.push_back(Acore::StringFormat("Cheat checks: {}",
                                        result.cheatReason.empty() ? "passed" : "rejected, " + result.cheatReason));
    lines.push_back(Acore::StringFormat("Result: {}", result.accepted ? "ACCEPTED" : "REJECTED"));

    if (from)
        lines.push_back(Acore::StringFormat("Stored: link {}, path {}", from->hasLinkTo(to) ? "yes" : "no",
                                            from->hasPathTo(to)
                                                ? (from->getPathTo(to)->getComplete() ? "complete" : "partial")
                                                : "none"));

    TravelMgr::instance().ReleasePathingCreatures();
    return lines;
}

void TravelNodeMap::PrecomputeReachability(bool reportComponents)
{
    std::unordered_map<TravelNode*, std::vector<TravelNode*>> reverseAdj;
    for (auto* node : _nodes)
    {
        if (!node)
            continue;

        for (auto const& link : *node->getLinks())
            if (link.first)
                reverseAdj[link.first].push_back(node);
    }

    std::vector<TravelNode*> neighbors;
    auto collectUndirectedNeighbors = [&](TravelNode* current)
    {
        neighbors.clear();

        for (auto const& link : *current->getLinks())
            if (link.first)
                neighbors.push_back(link.first);

        auto it = reverseAdj.find(current);
        if (it != reverseAdj.end())
            neighbors.insert(neighbors.end(), it->second.begin(), it->second.end());
    };

    // Global components: all link types, also links to other maps.
    {
        std::unordered_set<TravelNode*> visited;
        uint32 nextId = 1;

        for (auto* node : _nodes)
        {
            if (!node || visited.count(node))
                continue;

            uint32 const id = nextId++;
            std::queue<TravelNode*> q;
            q.push(node);
            visited.insert(node);

            while (!q.empty())
            {
                TravelNode* current = q.front();
                q.pop();
                current->setComponentId(id);

                collectUndirectedNeighbors(current);
                for (auto* neighbor : neighbors)
                {
                    if (visited.count(neighbor))
                        continue;

                    visited.insert(neighbor);
                    q.push(neighbor);
                }
            }
        }
    }

    // Same-map components. The crop pass uses them, so that a portal route is not a map alternative.
    {
        std::unordered_set<TravelNode*> visited;
        uint32 nextId = 1;

        for (auto* node : _nodes)
        {
            if (!node || visited.count(node))
                continue;

            uint32 const id = nextId++;
            uint32 const mapId = node->GetMapId();
            std::queue<TravelNode*> q;
            q.push(node);
            visited.insert(node);

            while (!q.empty())
            {
                TravelNode* current = q.front();
                q.pop();
                current->setMapComponentId(id);

                collectUndirectedNeighbors(current);
                for (auto* neighbor : neighbors)
                {
                    if (visited.count(neighbor) || neighbor->GetMapId() != mapId)
                        continue;

                    visited.insert(neighbor);
                    q.push(neighbor);
                }
            }
        }
    }

    if (reportComponents)
        logComponentConnectivity();
}
