/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NewRpgBaseAction.h"
#include "BroadcastHelper.h"
#include "ChatHelper.h"
#include "Creature.h"
#include "DBCStores.h"
#include "GameObject.h"
#include "GatherNodeMgr.h"
#include "GossipDef.h"
#include "GridTerrainData.h"
#include "IVMapMgr.h"
#include "NewRpgHelpers.h"
#include "NewRpgInfo.h"
#include "QuestLevelRules.h"
#include "NewRpgStrategy.h"
#include "Object.h"
#include "ObjectAccessor.h"
#include "ObjectDefines.h"
#include "ObjectGuid.h"
#include "ObjectMgr.h"
#include "OutdoorPvPMgr.h"
#include "PathGenerator.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "Position.h"
#include "QuestDef.h"
#include "QuestPackets.h"
#include "Random.h"
#include "RandomPlayerbotMgr.h"
#include "SharedDefines.h"
#include "StatsWeightCalculator.h"
#include "Timer.h"
#include "TravelMgr.h"
#include "World.h"
#include "G3D/Vector2.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

namespace
{
    constexpr float FlightMasterSearchDistance = 1500.0f;
    constexpr uint32 MaxFlightMasterCandidates = 5;
    constexpr uint32 ScoredRouteChoices = 3;
    constexpr uint32 RouteWeights[ScoredRouteChoices] = {3, 2, 1};
    // quest_poi uses ObjectiveIndex 16 for exploration/event objectives; the core sets Explored
    // through AreaExploredOrEventHappens.
    constexpr int32 ExplorePoiObjectiveIndex = 16;

    struct QuestPoint
    {
        float x;
        float y;
    };

    struct ReachableFlightMaster
    {
        TravelMgr::FlightMasterInfo const* info;
        float walkLength = 0.0f;
    };

    struct ScoredFlightRoute
    {
        TravelMgr::FlightMasterInfo const* origin = nullptr;
        std::vector<uint32> path;
        float score = 0.0f;
        float walkLength = 0.0f;
        float flightLength = 0.0f;
        float remainingLength = 0.0f;
    };

    std::vector<QuestPoint> CollectQuestPoints(Player* bot, PlayerbotAI* botAI)
    {
        std::vector<QuestPoint> points;
        for (uint16 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
        {
            uint32 const questId = bot->GetQuestSlotQuestId(slot);
            if (!questId || botAI->lowPriorityQuest.find(questId) != botAI->lowPriorityQuest.end())
                continue;

            QuestStatus const status = bot->GetQuestStatus(questId);
            if (status != QUEST_STATUS_INCOMPLETE && status != QUEST_STATUS_COMPLETE)
                continue;

            Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
            QuestPOIVector const* pois = sObjectMgr->GetQuestPOIVector(questId);
            if (!quest || !pois)
                continue;

            QuestStatusData const& q_status = bot->getQuestStatusMap().at(questId);
            bool const complete = status == QUEST_STATUS_COMPLETE;

            auto objectiveSatisfied = [&](int32 objectiveIdx) -> bool
            {
                if (objectiveIdx >= 0 && objectiveIdx < QUEST_OBJECTIVES_COUNT)
                {
                    return quest->RequiredNpcOrGo[objectiveIdx] == 0 ||
                           q_status.CreatureOrGOCount[objectiveIdx] >=
                               quest->RequiredNpcOrGoCount[objectiveIdx];
                }
                if (objectiveIdx >= QUEST_OBJECTIVES_COUNT &&
                    objectiveIdx < QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT)
                {
                    int32 const itemIdx = objectiveIdx - QUEST_OBJECTIVES_COUNT;
                    return quest->RequiredItemId[itemIdx] == 0 ||
                           q_status.ItemCount[itemIdx] >= quest->RequiredItemCount[itemIdx];
                }
                if (objectiveIdx == ExplorePoiObjectiveIndex)
                    return q_status.Explored;
                return false;
            };

            for (QuestPOI const& poi : *pois)
            {
                if (poi.MapId != bot->GetMapId() || poi.points.empty())
                    continue;

                // Incomplete quests target unsatisfied objective POIs; completed ones the turn-in.
                if (poi.ObjectiveIndex == -1)
                {
                    if (!complete)
                        continue;
                }
                else if (complete || objectiveSatisfied(poi.ObjectiveIndex))
                {
                    continue;
                }

                float x = 0.0f;
                float y = 0.0f;
                for (QuestPOIPoint const& point : poi.points)
                {
                    x += point.x;
                    y += point.y;
                }

                points.push_back({x / float(poi.points.size()), y / float(poi.points.size())});
            }
        }

        return points;
    }

    float DistanceToQuestPoints(TaxiNodesEntry const* node, std::vector<QuestPoint> const& points)
    {
        float distance = std::numeric_limits<float>::max();
        for (QuestPoint const& point : points)
        {
            float const dx = node->x - point.x;
            float const dy = node->y - point.y;
            distance = std::min(distance, std::sqrt(dx * dx + dy * dy));
        }

        return distance;
    }

    uint64 TaxiEdgeKey(uint32 from, uint32 to)
    {
        return (uint64(from) << 32) | uint64(to);
    }

    std::unordered_map<uint64, uint32> const& TaxiPathByEdge()
    {
        static std::unordered_map<uint64, uint32> const paths = []
        {
            std::unordered_map<uint64, uint32> result;
            for (uint32 i = 0; i < sTaxiPathStore.GetNumRows(); ++i)
            {
                TaxiPathEntry const* entry = sTaxiPathStore.LookupEntry(i);
                if (entry)
                    result.emplace(TaxiEdgeKey(entry->from, entry->to), entry->ID);
            }
            return result;
        }();
        return paths;
    }

    float TaxiRouteLength(std::vector<uint32> const& path)
    {
        if (path.size() < 2)
            return 0.0f;

        float length = 0.0f;
        for (size_t i = 1; i < path.size(); ++i)
        {
            TaxiNodesEntry const* from = sTaxiNodesStore.LookupEntry(path[i - 1]);
            TaxiNodesEntry const* to = sTaxiNodesStore.LookupEntry(path[i]);
            if (!from || !to || from->map_id != to->map_id)
                return 0.0f;

            float segment = 0.0f;
            auto const& pathsByEdge = TaxiPathByEdge();
            auto const edge = pathsByEdge.find(TaxiEdgeKey(path[i - 1], path[i]));
            if (edge != pathsByEdge.end() && edge->second < sTaxiPathNodesByPath.size())
            {
                TaxiPathNodeList const& nodes = sTaxiPathNodesByPath[edge->second];
                for (size_t j = 1; j < nodes.size(); ++j)
                {
                    TaxiPathNodeEntry const* previous = nodes[j - 1];
                    TaxiPathNodeEntry const* current = nodes[j];
                    if (!previous || !current || previous->mapid != current->mapid)
                    {
                        segment = 0.0f;
                        break;
                    }
                    float const dx = current->x - previous->x;
                    float const dy = current->y - previous->y;
                    float const dz = current->z - previous->z;
                    segment += std::sqrt(dx * dx + dy * dy + dz * dz);
                }
            }

            // Fall back to the node-to-node distance only when the waypoint list is unavailable.
            if (segment <= 0.0f)
            {
                float const dx = to->x - from->x;
                float const dy = to->y - from->y;
                float const dz = to->z - from->z;
                segment = std::sqrt(dx * dx + dy * dy + dz * dz);
            }
            length += segment;
        }

        return length;
    }

    void GetWalkPathLength(Player* bot, WorldPosition const& destination, float& length)
    {
        WorldPosition start(bot);
        WorldPosition end = destination;
        std::vector<WorldPosition> path = start.getPathTo(end, bot);

        // Long walks can exceed the chained mmap budget. Keep the candidate and score the direct
        // distance: an empty path cannot distinguish a very long walk from an unreachable origin,
        // and the travel stuck recovery handles the rare unreachable case.
        length = start.GetExactDist(destination);
        if (path.size() >= 2 && end.isPathTo(path, INTERACTION_DISTANCE * 2.0f))
        {
            length = 0.0f;
            for (size_t i = 1; i < path.size(); ++i)
                length += path[i - 1].GetExactDist(path[i].GetPositionX(), path[i].GetPositionY(),
                                                   path[i].GetPositionZ());
        }
    }
    constexpr float CrossMapPoiRank = 1.0e9f;
    constexpr uint64 PressureLogHashOffset = 14695981039346656037ull;
    constexpr uint64 PressureLogHashPrime = 1099511628211ull;
}

bool NewRpgBaseAction::isUseful() { return !bot->isMoving() || bot->IsInFlight(); }

bool NewRpgBaseAction::MoveFarTo(WorldPosition dest)
{
    if (dest == WorldPosition())
        return false;

    if (bot->IsInFlight())
    {
        botAI->rpgInfo.stuckTs = getMSTime();
        botAI->rpgInfo.stuckAttempts = 0;
        return true;
    }

    if (!CanOverrideMovement(MovementPriority::MOVEMENT_NORMAL))
        return false;

    if (dest != botAI->rpgInfo.moveFarPos)
    {
        // clear stuck information if it's a new dest
        botAI->rpgInfo.SetMoveFarTo(dest);
    }

    bool const inCombat = bot->IsInCombat();
    if (inCombat)
    {
        botAI->rpgInfo.stuckTs = getMSTime();
        botAI->rpgInfo.stuckAttempts = 0;
    }

    // GetDistance does not check the map, so a destination on a different map gets no stuck check.
    bool const onTransport = bot->GetTransport() != nullptr;
    bool const crossMap = bot->GetMapId() != dest.GetMapId();
    bool const waitingAtDock = !onTransport && !crossMap && IsHoldingAtDockWait();
    if (onTransport || crossMap || waitingAtDock)
    {
        botAI->rpgInfo.stuckTs = getMSTime();
        botAI->rpgInfo.stuckAttempts = 0;
        return MoveTo2(dest);
    }

    // stuck check
    float disToDest = bot->GetDistance(dest);
    // Require a meaningful improvement (5yd) to reset the stuck counter.
    // The old 1yd threshold was small enough that bots oscillating back
    // and forth around an obstacle would keep "making progress" forever
    // and never trigger the teleport recovery below.
    if (disToDest + 5.0f < botAI->rpgInfo.nearestMoveFarDis)
    {
        botAI->rpgInfo.nearestMoveFarDis = disToDest;
        botAI->rpgInfo.stuckTs = getMSTime();
        botAI->rpgInfo.stuckAttempts = 0;
    }
    else if (!inCombat && ++botAI->rpgInfo.stuckAttempts >= 5 &&
             GetMSTimeDiffToNow(botAI->rpgInfo.stuckTs) >= stuckTime)
    {
        // No meaningful progress toward dest for `stuckTime`: fall
        // back to teleporting directly so the bot can get on with
        // its RPG objective instead of oscillating indefinitely.
        botAI->rpgInfo.stuckTs = getMSTime();
        botAI->rpgInfo.stuckAttempts = 0;
        AreaTableEntry const* entry = sAreaTableStore.LookupEntry(bot->GetZoneId());
        std::string zone_name = PlayerbotAI::GetLocalizedAreaName(entry);
        LOG_DEBUG(
            "playerbots",
            "[New RPG] Teleport {} from ({},{},{},{}) to ({},{},{},{}) as it stuck when moving far - Zone: {} ({})",
            bot->GetName(), bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), bot->GetMapId(),
            dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(), dest.GetMapId(), bot->GetZoneId(),
            zone_name);
        bot->RemoveAurasWithInterruptFlags(AURA_INTERRUPT_FLAG_TELEPORTED | AURA_INTERRUPT_FLAG_CHANGE_MAP);
        return bot->TeleportTo(dest);
    }
    return MoveTo2(dest);
}

bool NewRpgBaseAction::MoveWorldObjectTo(ObjectGuid guid, float distance)
{
    if (IsWaitingForLastMove(MovementPriority::MOVEMENT_NORMAL))
        return false;

    WorldObject* object = botAI->GetWorldObject(guid);
    if (!object)
        return false;
    float x = object->GetPositionX();
    float y = object->GetPositionY();
    float z = object->GetPositionZ();
    float mapId = object->GetMapId();
    float angle = 0.f;

    if (!object->ToUnit() || !object->ToUnit()->isMoving())
        angle = object->GetAngle(bot) + (M_PI * irand(-25, 25) / 100.0);  // Closest 45 degrees towards the target
    else
        angle = object->GetOrientation() +
                (M_PI * irand(-25, 25) / 100.0);  // 45 degrees infront of target (leading it's movement)

    float rnd = rand_norm();
    x += cos(angle) * distance * rnd;
    y += sin(angle) * distance * rnd;
    if (!object->GetMap()->CheckCollisionAndGetValidCoords(object, object->GetPositionX(), object->GetPositionY(),
                                                           object->GetPositionZ(), x, y, z))
    {
        x = object->GetPositionX();
        y = object->GetPositionY();
        z = object->GetPositionZ();
    }
    return MoveTo(mapId, x, y, z, false, false, false, true);
}

bool NewRpgBaseAction::MoveRandomNear(float moveStep, MovementPriority priority, WorldObject*)
{
    if (IsWaitingForLastMove(priority))
        return false;

    Map* map = bot->GetMap();
    const float x = bot->GetPositionX();
    const float y = bot->GetPositionY();
    const float z = bot->GetPositionZ();
    // Previously: attempts = 1. A single random sample often landed in
    // water / blocked geometry / unreachable poly, the function returned
    // false, and the caller had no fallback — bot stood still. Retry a
    // handful of times with a fresh distance each loop so a bad roll
    // doesn't lock the bot in place.
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        float distance = (0.4f + rand_norm() * 0.6f) * moveStep;
        float angle = (float)rand_norm() * 2 * static_cast<float>(M_PI);
        float dx = x + distance * cos(angle);
        float dy = y + distance * sin(angle);
        float dz = z;

        PathGenerator path(bot);
        path.CalculatePath(dx, dy, dz);
        PathType type = path.GetPathType();
        uint32 typeOk = PATHFIND_NORMAL | PATHFIND_INCOMPLETE | PATHFIND_FARFROMPOLY;
        bool canReach = !(type & (~typeOk));

        if (!canReach)
            continue;

        if (!map->CanReachPositionAndGetValidCoords(bot, dx, dy, dz))
            continue;

        if (map->IsInWater(bot->GetPhaseMask(), dx, dy, dz, bot->GetCollisionHeight()))
            continue;

        bool moved = MoveTo(bot->GetMapId(), dx, dy, dz, false, false, false, true, priority);
        if (moved)
            return true;
    }

    return false;
}

/// @TODO: Fix redundant code
/// Quest related method refer to TalkToQuestGiverAction.h
bool NewRpgBaseAction::InteractWithNpcOrGameObjectForQuest(ObjectGuid guid)
{
    WorldObject* object = ObjectAccessor::GetWorldObject(*bot, guid);
    if (!object || !bot->CanInteractWithQuestGiver(object))
        return false;

    // Creature* creature = bot->GetNPCIfCanInteractWith(guid, UNIT_NPC_FLAG_NONE);
    // if (creature)
    // {
    //     WorldPacket packet(CMSG_GOSSIP_HELLO);
    //     packet << guid;
    //     bot->GetSession()->HandleGossipHelloOpcode(packet);
    // }

    bot->PrepareQuestMenu(guid);
    QuestMenu const& menu = bot->PlayerTalkClass->GetQuestMenu();
    if (menu.Empty())
        return true;

    for (uint8 idx = 0; idx < menu.GetMenuItemCount(); idx++)
    {
        QuestMenuItem const& item = menu.GetItem(idx);
        Quest const* quest = sObjectMgr->GetQuestTemplate(item.QuestId);
        if (!quest)
            continue;

        if (IsQuestAcceptableFromMenu(item.QuestId, quest))
        {
            AcceptQuest(quest, guid);
            if (botAI->GetMaster())
                botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault(
                    "new_rpg_quest_accepted",
                    "Quest accepted %quest",
                    {{"%quest", ChatHelper::FormatQuest(quest)}}));
            BroadcastHelper::BroadcastQuestAccepted(botAI, bot, quest);
            botAI->RecordQuestAccepted(quest->GetQuestId());
            LOG_DEBUG("playerbots", "[New RPG] {} accept quest {}", bot->GetName(), quest->GetQuestId());
        }
        if (bot->GetQuestStatus(item.QuestId) == QUEST_STATUS_COMPLETE && bot->CanRewardQuest(quest, 0, false))
        {
            TurnInQuest(quest, guid);
            if (botAI->GetMaster())
                botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault(
                    "new_rpg_quest_rewarded",
                    "Quest rewarded %quest",
                    {{"%quest", ChatHelper::FormatQuest(quest)}}));
            BroadcastHelper::BroadcastQuestTurnedIn(botAI, bot, quest);
            botAI->RecordQuestRewarded(quest->GetQuestId());
            LOG_DEBUG("playerbots", "[New RPG] {} turned in quest {}", bot->GetName(), quest->GetQuestId());
        }
    }
    return true;
}

bool NewRpgBaseAction::IsWithinInteractionDist(Object* questGiver)
{
    // This is a variant of Player::CanInteractWithQuestGiver
    // that only keep the distance check
    switch (questGiver->GetTypeId())
    {
        case TYPEID_UNIT:
        {
            ObjectGuid guid = questGiver->GetGUID();
            // unit checks
            if (!guid)
                return false;

            // exist (we need look pets also for some interaction (quest/etc)
            Creature* creature = ObjectAccessor::GetCreatureOrPetOrVehicle(*bot, guid);
            if (!creature)
                return false;

            if (!creature->IsWithinDistInMap(bot, INTERACTION_DISTANCE))
                return false;

            return true;
        }
        case TYPEID_GAMEOBJECT:
        {
            ObjectGuid guid = questGiver->GetGUID();
            if (GameObject* go = bot->GetMap()->GetGameObject(guid))
            {
                if (go->IsWithinDistInMap(bot))
                {
                    return true;
                }
            }
            return false;
        }
        // case TYPEID_PLAYER:
        //     return bot->IsAlive() && questGiver->ToPlayer()->IsAlive();
        // case TYPEID_ITEM:
        //     return bot->IsAlive();
        default:
            break;
    }
    return false;
}

bool NewRpgBaseAction::AcceptQuest(Quest const* quest, ObjectGuid guid)
{
    WorldPacket p(CMSG_QUESTGIVER_ACCEPT_QUEST);
    uint32 unk1 = 0;
    p << guid << quest->GetQuestId() << unk1;
    p.rpos(0);
    bot->GetSession()->HandleQuestgiverAcceptQuestOpcode(p);

    return true;
}

bool NewRpgBaseAction::TurnInQuest(Quest const* quest, ObjectGuid guid)
{
    uint32 questID = quest->GetQuestId();

    if (bot->GetQuestRewardStatus(questID))
    {
        return false;
    }

    if (!bot->CanRewardQuest(quest, false))
    {
        return false;
    }

    bot->PlayDistanceSound(621);

    WorldPacket p(CMSG_QUESTGIVER_CHOOSE_REWARD);
    p << guid << quest->GetQuestId();
    if (quest->GetRewChoiceItemsCount() <= 1)
    {
        p << 0;
        bot->GetSession()->HandleQuestgiverChooseRewardOpcode(p);
    }
    else
    {
        uint32 bestId = BestRewardIndex(quest);
        p << bestId;
        bot->GetSession()->HandleQuestgiverChooseRewardOpcode(p);
    }

    return true;
}

uint32 NewRpgBaseAction::BestRewardIndex(Quest const* quest)
{
    ItemIds returnIds;
    ItemUsage bestUsage = ITEM_USAGE_NONE;
    if (quest->GetRewChoiceItemsCount() <= 1)
        return 0;
    else
    {
        for (uint8 i = 0; i < quest->GetRewChoiceItemsCount(); ++i)
        {
            ItemUsage usage = AI_VALUE2(ItemUsage, "item usage", quest->RewardChoiceItemId[i]);
            if (usage == ITEM_USAGE_EQUIP || usage == ITEM_USAGE_REPLACE)
                bestUsage = ITEM_USAGE_EQUIP;
            else if (usage == ITEM_USAGE_BAD_EQUIP && bestUsage != ITEM_USAGE_EQUIP)
                bestUsage = usage;
            else if (usage != ITEM_USAGE_NONE && bestUsage == ITEM_USAGE_NONE)
                bestUsage = usage;
        }
        StatsWeightCalculator calc(bot);
        uint32 best = 0;
        float bestScore = 0;
        for (uint8 i = 0; i < quest->GetRewChoiceItemsCount(); ++i)
        {
            ItemUsage usage = AI_VALUE2(ItemUsage, "item usage", quest->RewardChoiceItemId[i]);
            if (usage == bestUsage || usage == ITEM_USAGE_REPLACE)
            {
                uint32 const itemId = quest->RewardChoiceItemId[i];
                ItemTemplate const* rewardProto = sObjectMgr->GetItemTemplate(itemId);
                uint8 rewardSlot = NULL_SLOT;
                if (rewardProto)
                    rewardSlot = botAI->FindEquipSlot(rewardProto, NULL_SLOT, true);
                float score = calc.CalculateItem(itemId, 0, rewardSlot);
                if (score > bestScore)
                {
                    bestScore = score;
                    best = i;
                }
            }
        }
        return best;
    }
}

bool NewRpgBaseAction::OrganizeQuestLog()
{
    int32 freeSlotNum = 0;

    for (uint16 i = 0; i < MAX_QUEST_LOG_SIZE; ++i)
    {
        uint32 questId = bot->GetQuestSlotQuestId(i);
        if (!questId)
            freeSlotNum++;
    }

    // it's ok if we have two more free slots
    if (freeSlotNum >= 2)
        return false;

    auto dropSlot = [&](uint16 slot, Quest const* quest, QuestDropReason reason) -> bool
    {
        LOG_DEBUG("playerbots", "[New RPG] {} drop quest {}", bot->GetName(), quest->GetQuestId());
        WorldPacket packet(CMSG_QUESTLOG_REMOVE_QUEST);
        packet << (uint8)slot;
        WorldPackets::Quest::QuestLogRemoveQuest removeQuest(std::move(packet));
        removeQuest.Read();
        bot->GetSession()->HandleQuestLogRemoveQuest(removeQuest);
        if (bot->GetQuestSlotQuestId(slot) != 0)
            return false;

        if (botAI->GetMaster())
            botAI->TellMasterNoFacing(PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "new_rpg_quest_dropped",
                "Quest dropped %quest",
                {{"%quest", ChatHelper::FormatQuest(quest)}}));
        botAI->RecordQuestDropped(quest->GetQuestId(), reason);
        return true;
    };

    // remove quests that not worth doing or not capable of doing
    int32 dropped = 0;
    for (uint16 i = 0; i < MAX_QUEST_LOG_SIZE; ++i)
    {
        uint32 questId = bot->GetQuestSlotQuestId(i);
        if (!questId)
            continue;

        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        bool const worthDoing = NewRpgHelpers::IsQuestWorthDoing(bot, quest);
        bool const capableDoing = NewRpgHelpers::IsQuestCapableDoing(bot, quest);
        bool const failed = bot->GetQuestStatus(questId) == QUEST_STATUS_FAILED;
        if (!worthDoing || !capableDoing || failed)
        {
            QuestDropReason const reason = !worthDoing    ? QuestDropReason::NotWorth
                                           : !capableDoing ? QuestDropReason::NotCapable
                                                           : QuestDropReason::Failed;
            if (dropSlot(i, quest, reason))
                dropped++;
        }
    }

    freeSlotNum += dropped;
    if (freeSlotNum < 2)
    {
        // Skip the scan when the quest log did not change since the last scan.
        uint64 logKey = PressureLogHashOffset;
        for (uint16 i = 0; i < MAX_QUEST_LOG_SIZE; ++i)
        {
            logKey ^= bot->GetQuestSlotQuestId(i);
            logKey *= PressureLogHashPrime;
        }

        if (botAI->rpgInfo.pressureLogKey == logKey)
            return true;

        botAI->rpgInfo.pressureLogKey = logKey;
    }
    while (freeSlotNum < 2)
    {
        uint16 worstSlot = MAX_QUEST_LOG_SIZE;
        float worstDist = -1.0f;
        for (uint16 i = 0; i < MAX_QUEST_LOG_SIZE; ++i)
        {
            uint32 questId = bot->GetQuestSlotQuestId(i);
            if (!questId)
                continue;

            Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
            // Never drop sort quests (class, profession, holiday).
            if (quest->GetZoneOrSort() < 0)
                continue;

            // Use x/y only: a height lookup can load the terrain of a far grid.
            bool const complete = bot->GetQuestStatus(questId) == QUEST_STATUS_COMPLETE;
            float dist = std::numeric_limits<float>::max();
            bool hasSameMapPoi = false;
            bool hasOtherMapPoi = false;
            if (QuestPOIVector const* pois = sObjectMgr->GetQuestPOIVector(questId))
            {
                for (QuestPOI const& poi : *pois)
                {
                    // A completed quest uses only its turn-in POI (ObjectiveIndex -1).
                    if (complete && poi.ObjectiveIndex != -1)
                        continue;

                    if (poi.points.empty())
                        continue;

                    if (poi.MapId != bot->GetMapId())
                    {
                        hasOtherMapPoi = true;
                        continue;
                    }

                    float dx = 0.0f, dy = 0.0f;
                    for (QuestPOIPoint const& point : poi.points)
                    {
                        dx += point.x;
                        dy += point.y;
                    }
                    dx /= float(poi.points.size());
                    dy /= float(poi.points.size());

                    hasSameMapPoi = true;
                    float const d = bot->GetDistance2d(dx, dy);
                    if (d < dist)
                        dist = d;
                }
            }

            // Drop a quest with no POI first, then a quest with POIs only on other maps.
            if (!hasSameMapPoi)
                dist = hasOtherMapPoi ? CrossMapPoiRank : std::numeric_limits<float>::max();

            if (dist > worstDist)
            {
                worstDist = dist;
                worstSlot = i;
            }
        }

        if (worstSlot == MAX_QUEST_LOG_SIZE)
            break;

        Quest const* worstQuest = sObjectMgr->GetQuestTemplate(bot->GetQuestSlotQuestId(worstSlot));
        if (!dropSlot(worstSlot, worstQuest, QuestDropReason::LogFull))
            break;

        // If the bot can accept the quest again, it accepts and drops it in a loop.
        botAI->lowPriorityQuest.insert(worstQuest->GetQuestId());
        freeSlotNum++;
    }

    return true;
}

bool NewRpgBaseAction::SearchQuestGiverAndAcceptOrReward()
{
    OrganizeQuestLog();
    ObjectGuid npcOrGo = AI_VALUE(ObjectGuid, "new rpg quest giver");
    if (!npcOrGo)
        return false;

    WorldObject* object = ObjectAccessor::GetWorldObject(*bot, npcOrGo);
    if (!object)
        return false;

    NewRpgInfo& info = botAI->rpgInfo;
    if (info.questGiver != npcOrGo || GetMSTimeDiffToNow(info.questGiverLastTry) > questGiverRetryGap)
    {
        info.questGiver = npcOrGo;
        info.questGiverSince = getMSTime();
    }
    info.questGiverLastTry = getMSTime();

    // Unreachable, or an offer the interaction never clears: let the status action and grinding resume.
    if (GetMSTimeDiffToNow(info.questGiverSince) > questGiverGiveUpTime)
    {
        LOG_DEBUG("playerbots", "[New RPG] {} gives up on quest giver {}", bot->GetName(), npcOrGo.ToString());
        info.ignoredQuestGivers.insert(npcOrGo);
        info.questGiver.Clear();
        return false;
    }

    if (bot->CanInteractWithQuestGiver(object))
    {
        InteractWithNpcOrGameObjectForQuest(npcOrGo);
        SetNextMovementDelay(questGiverStayTime, MovementPriority::MOVEMENT_NORMAL);
        return true;
    }
    return MoveWorldObjectTo(npcOrGo);
}

bool NewRpgBaseAction::IsQuestAcceptableFromMenu(uint32 questId, Quest const* quest)
{
    if (botAI->lowPriorityQuest.find(questId) != botAI->lowPriorityQuest.end())
        return false;

    return bot->GetQuestStatus(questId) == QUEST_STATUS_NONE && bot->CanTakeQuest(quest, false) &&
           bot->CanAddQuest(quest, false) && NewRpgHelpers::IsQuestWorthDoing(bot, quest) &&
           NewRpgHelpers::IsQuestCapableDoing(bot, quest);
}

static std::vector<float> GenerateRandomWeights(int n)
{
    std::vector<float> weights(n);
    float sum = 0.0;

    for (int i = 0; i < n; ++i)
    {
        weights[i] = rand_norm();
        sum += weights[i];
    }
    for (int i = 0; i < n; ++i)
    {
        weights[i] /= sum;
    }
    return weights;
}

bool NewRpgBaseAction::AddQuestPoi(QuestPOI const& qPoi, std::vector<POIInfo>& poiInfo)
{
    if (qPoi.points.empty())
        return false;

    float dx = 0.0f, dy = 0.0f;
    std::vector<float> weights = GenerateRandomWeights(qPoi.points.size());
    for (size_t i = 0; i < qPoi.points.size(); i++)
    {
        QuestPOIPoint const& point = qPoi.points[i];
        dx += point.x * weights[i];
        dy += point.y * weights[i];
    }

    if (bot->GetDistance2d(dx, dy) >= 1500.0f)
        return false;

    float const dz = std::max(bot->GetMap()->GetHeight(dx, dy, MAX_HEIGHT), bot->GetMap()->GetWaterLevel(dx, dy));
    if (dz == INVALID_HEIGHT || dz == VMAP_INVALID_HEIGHT_VALUE)
        return false;

    poiInfo.push_back({{dx, dy}, qPoi.ObjectiveIndex});
    return true;
}

bool NewRpgBaseAction::GetQuestPOIPosAndObjectiveIdx(uint32 questId, std::vector<POIInfo>& poiInfo, bool toComplete)
{
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    if (!quest)
        return false;

    QuestPOIVector const* poiVector = sObjectMgr->GetQuestPOIVector(questId);
    if (!poiVector)
    {
        return false;
    }

    QuestStatusData const& q_status = bot->getQuestStatusMap().at(questId);

    if (toComplete && q_status.Status == QUEST_STATUS_COMPLETE)
    {
        for (QuestPOI const& qPoi : *poiVector)
        {
            if (qPoi.MapId != bot->GetMapId())
                continue;

            // not the poi pos to reward quest
            if (qPoi.ObjectiveIndex != -1)
                continue;

            AddQuestPoi(qPoi, poiInfo);
        }

        if (poiInfo.empty())
            return false;

        return true;
    }

    if (q_status.Status != QUEST_STATUS_INCOMPLETE)
        return false;

    // Get incomplete quest objective index
    std::vector<int32> incompleteObjectiveIdx;
    for (int i = 0; i < QUEST_OBJECTIVES_COUNT; i++)
    {
        int32 npcOrGo = quest->RequiredNpcOrGo[i];
        if (!npcOrGo)
            continue;

        if (q_status.CreatureOrGOCount[i] < quest->RequiredNpcOrGoCount[i])
            incompleteObjectiveIdx.push_back(i);
    }
    for (int i = 0; i < QUEST_ITEM_OBJECTIVES_COUNT; i++)
    {
        uint32 itemId = quest->RequiredItemId[i];
        if (!itemId)
            continue;

        if (q_status.ItemCount[i] < quest->RequiredItemCount[i])
            incompleteObjectiveIdx.push_back(QUEST_OBJECTIVES_COUNT + i);
    }

    // Get POIs to go
    for (QuestPOI const& qPoi : *poiVector)
    {
        if (qPoi.MapId != bot->GetMapId())
            continue;

        bool inComplete = false;
        for (uint32 objective : incompleteObjectiveIdx)
        {
            if (qPoi.ObjectiveIndex == static_cast<int32>(objective))
            {
                inComplete = true;
                break;
            }
        }
        if (!inComplete)
            continue;
        AddQuestPoi(qPoi, poiInfo);
    }

    if (poiInfo.size() == 0)
    {
        // LOG_DEBUG("playerbots", "[New rpg] {}: No available poi can be found for quest {}", bot->GetName(), questId);
        return false;
    }

    return true;
}

WorldPosition NewRpgBaseAction::SelectRandomGrindPos(Player* bot)
{
    std::vector<WorldLocation> const& locs = sTravelMgr.GetLocsPerLevelCache(bot->GetLevel());
    float hiRange = 500.0f;
    float loRange = 2500.0f;
    if (bot->GetLevel() < 5)
    {
        hiRange /= 3;
        loRange /= 3;
    }
    std::vector<WorldLocation> lo_prepared_locs, hi_prepared_locs;

    bool inCity = false;
    if (AreaTableEntry const* zone = sAreaTableStore.LookupEntry(bot->GetZoneId()))
    {
        if (zone->flags & AREA_FLAG_CAPITAL)
            inCity = true;
    }

    for (auto& loc : locs)
    {
        if (bot->GetMapId() != loc.GetMapId())
            continue;

        if (bot->GetExactDist(loc) > 2500.0f)
            continue;

        if (!inCity && bot->GetMap()->GetZoneId(bot->GetPhaseMask(), loc.GetPositionX(), loc.GetPositionY(),
                                                loc.GetPositionZ()) != bot->GetZoneId())
            continue;

        if (bot->GetExactDist(loc) < hiRange)
        {
            hi_prepared_locs.push_back(loc);
        }

        if (bot->GetExactDist(loc) < loRange)
        {
            lo_prepared_locs.push_back(loc);
        }
    }
    WorldPosition dest{};
    if (urand(1, 100) <= 50 && !hi_prepared_locs.empty())
    {
        uint32 idx = urand(0, hi_prepared_locs.size() - 1);
        dest = hi_prepared_locs[idx];
    }
    else if (!lo_prepared_locs.empty())
    {
        uint32 idx = urand(0, lo_prepared_locs.size() - 1);
        dest = lo_prepared_locs[idx];
    }
    LOG_DEBUG("playerbots", "[New RPG] Bot {} select random grind pos Map:{} X:{} Y:{} Z:{} ({}+{} available in {})",
              bot->GetName(), dest.GetMapId(), dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(),
              hi_prepared_locs.size(), lo_prepared_locs.size() - hi_prepared_locs.size(), locs.size());
    return dest;
}

WorldPosition NewRpgBaseAction::SelectRandomCampPos(Player* bot)
{
    const std::vector<WorldLocation> locs = sTravelMgr.GetTravelHubs(bot);

    bool inCity = false;

    if (AreaTableEntry const* zone = sAreaTableStore.LookupEntry(bot->GetZoneId()))
    {
        if (zone->flags & AREA_FLAG_CAPITAL)
            inCity = true;
    }

    std::vector<WorldLocation> prepared_locs;
    for (auto& loc : locs)
    {
        if (bot->GetMapId() != loc.GetMapId())
            continue;

        float range = bot->GetLevel() <= 5 ? 500.0f : 2500.0f;
        if (bot->GetExactDist(loc) > range)
            continue;

        if (bot->GetExactDist(loc) < 50.0f)
            continue;

        if (!inCity && bot->GetMap()->GetZoneId(bot->GetPhaseMask(), loc.GetPositionX(), loc.GetPositionY(),
                                                loc.GetPositionZ()) != bot->GetZoneId())
            continue;

        prepared_locs.push_back(loc);
    }
    WorldPosition dest{};
    if (!prepared_locs.empty())
    {
        uint32 idx = urand(0, prepared_locs.size() - 1);
        dest = prepared_locs[idx];
    }
    LOG_DEBUG("playerbots", "[New RPG] Bot {} select random inn keeper pos Map:{} X:{} Y:{} Z:{} ({} available in {})",
              bot->GetName(), dest.GetMapId(), dest.GetPositionX(), dest.GetPositionY(), dest.GetPositionZ(),
              prepared_locs.size(), locs.size());
    return dest;
}

bool NewRpgBaseAction::SelectRandomFlightTaxiNode(uint32& flightMasterEntry, WorldPosition& flightMasterPos,
                                                  std::vector<uint32>& path, bool questAware)
{
    TravelMgr::FlightMasterInfo const* info = sTravelMgr.GetNearestFlightMasterInfo(bot);
    if (!info)
        return false;

    std::vector<ScoredFlightRoute> scoredRoutes;
    if (questAware)
    {
        std::vector<QuestPoint> const questPoints = CollectQuestPoints(bot, botAI);
        if (!questPoints.empty())
        {
            // Origins are same-map flight masters within 1,500 yd, or anywhere in the bot's
            // current zone (the closest flight master across a zone border is also valid).
            std::vector<ReachableFlightMaster> origins;
            for (TravelMgr::FlightMasterInfo const* candidate :
                 sTravelMgr.GetFlightMastersWithin(bot, FlightMasterSearchDistance,
                                                   MaxFlightMasterCandidates, bot->GetZoneId()))
            {
                float walkLength = 0.0f;
                GetWalkPathLength(bot, candidate->pos, walkLength);
                origins.push_back({candidate, walkLength});
            }

            float const runSpeed = std::max(bot->GetSpeed(MOVE_RUN), 1.0f);
            float const flightSpeed = std::max(sWorld->getFloatConfig(CONFIG_TAXI_FLIGHT_SPEED), runSpeed);
            for (ReachableFlightMaster const& origin : origins)
            {
                for (std::vector<uint32>& flightPath : sTravelMgr.GetReachableFlightPaths(bot, origin.info))
                {
                    TaxiNodesEntry const* destination = sTaxiNodesStore.LookupEntry(flightPath.back());
                    if (!destination || destination->map_id != bot->GetMapId())
                        continue;

                    float const flightLength = TaxiRouteLength(flightPath);
                    if (flightLength <= 0.0f)
                        continue;

                    float const remainingLength = DistanceToQuestPoints(destination, questPoints);
                    if (remainingLength == std::numeric_limits<float>::max())
                        continue;

                    ScoredFlightRoute route;
                    route.origin = origin.info;
                    route.path = flightPath;
                    route.walkLength = origin.walkLength;
                    route.flightLength = flightLength;
                    route.remainingLength = remainingLength;
                    route.score = route.walkLength / runSpeed + route.flightLength / flightSpeed +
                                  route.remainingLength / runSpeed;
                    scoredRoutes.push_back(std::move(route));
                }
            }

            if (!scoredRoutes.empty())
            {
                std::sort(scoredRoutes.begin(), scoredRoutes.end(),
                          [](ScoredFlightRoute const& left, ScoredFlightRoute const& right)
                          { return left.score < right.score; });

                size_t const choices = std::min<size_t>(ScoredRouteChoices, scoredRoutes.size());
                uint32 totalWeight = 0;
                for (size_t i = 0; i < choices; ++i)
                    totalWeight += RouteWeights[i];

                uint32 const roll = urand(1, totalWeight);
                uint32 accumulated = 0;
                size_t pick = 0;
                for (size_t i = 0; i < choices; ++i)
                {
                    accumulated += RouteWeights[i];
                    if (roll <= accumulated)
                    {
                        pick = i;
                        break;
                    }
                }

                ScoredFlightRoute const& route = scoredRoutes[pick];
                flightMasterEntry = route.origin->templateEntry;
                flightMasterPos = route.origin->pos;
                path = route.path;
                LOG_DEBUG("playerbots",
                          "[New RPG] Bot {} select quest-aware flight from:{} (node {}) to:{} "
                          "(score {:.0f}s, walk {:.0f}y, flight {:.0f}y, remaining {:.0f}y, "
                          "{} origins, {} routes)",
                          bot->GetName(), flightMasterEntry, path.front(), path.back(), route.score,
                          route.walkLength, route.flightLength, route.remainingLength, origins.size(),
                          scoredRoutes.size());
                return true;
            }
        }
    }

    std::vector<std::vector<uint32>> availablePaths = sTravelMgr.GetOptimalFlightDestinations(bot);
    if (availablePaths.empty())
        return false;

    flightMasterEntry = info->templateEntry;
    flightMasterPos = info->pos;
    path = availablePaths[urand(0, availablePaths.size() - 1)];
    LOG_DEBUG("playerbots", "[New RPG] Bot {} select random flight taxi node from:{} (node {}) to:{} ({} available)",
              bot->GetName(), flightMasterEntry, path[0], path[path.size() - 1], availablePaths.size());
    return true;
}

bool NewRpgBaseAction::RandomChangeStatus(std::vector<NewRpgStatus> candidateStatus)
{
    std::vector<NewRpgStatus> availableStatus;
    uint32 probSum = 0;
    for (NewRpgStatus status : candidateStatus)
    {
        if (sPlayerbotAIConfig.RpgStatusProbWeight[status] == 0)
            continue;

        if (CheckRpgStatusAvailable(status))
        {
            availableStatus.push_back(status);
            probSum += sPlayerbotAIConfig.RpgStatusProbWeight[status];
        }
    }
    // Safety check. Default to "rest" if all RPG weights = 0
    if (availableStatus.empty() || probSum == 0)
    {
        botAI->rpgInfo.ChangeToRest();
        bot->SetStandState(UNIT_STAND_STATE_SIT);
        return true;
    }
    uint32 rand = urand(1, probSum);
    uint32 accumulate = 0;
    NewRpgStatus chosenStatus = RPG_STATUS_END;
    for (NewRpgStatus status : availableStatus)
    {
        accumulate += sPlayerbotAIConfig.RpgStatusProbWeight[status];
        if (accumulate >= rand)
        {
            chosenStatus = status;
            break;
        }
    }

    switch (chosenStatus)
    {
        case RPG_WANDER_RANDOM:
        {
            botAI->rpgInfo.ChangeToWanderRandom();
            return true;
        }
        case RPG_WANDER_NPC:
        {
            botAI->rpgInfo.ChangeToWanderNpc();
            return true;
        }
        case RPG_GO_GRIND:
        {
            WorldPosition pos = SelectRandomGrindPos(bot);
            if (pos != WorldPosition())
            {
                botAI->rpgInfo.ChangeToGoGrind(pos);
                return true;
            }
            return false;
        }
        case RPG_GO_CAMP:
        {
            WorldPosition pos = SelectRandomCampPos(bot);
            if (pos != WorldPosition())
            {
                botAI->rpgInfo.ChangeToGoCamp(pos);
                return true;
            }
            return false;
        }
        case RPG_DO_QUEST:
        {
            std::vector<uint32> availableQuests;
            for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            {
                uint32 questId = bot->GetQuestSlotQuestId(slot);
                if (botAI->lowPriorityQuest.find(questId) != botAI->lowPriorityQuest.end())
                    continue;

                std::vector<POIInfo> poiInfo;
                if (GetQuestPOIPosAndObjectiveIdx(questId, poiInfo, true))
                {
                    availableQuests.push_back(questId);
                }
            }
            if (availableQuests.size())
            {
                uint32 questId = availableQuests[urand(0, availableQuests.size() - 1)];
                Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
                if (quest)
                {
                    botAI->rpgInfo.ChangeToDoQuest(questId, quest);
                    return true;
                }
            }
            return false;
        }
        case RPG_TRAVEL_FLIGHT:
        {
            uint32 flightMasterEntry = 0;
            WorldPosition flightMasterPos;
            std::vector<uint32> path;
            if (SelectRandomFlightTaxiNode(flightMasterEntry, flightMasterPos, path, true))
            {
                botAI->rpgInfo.ChangeToTravelFlight(flightMasterEntry, flightMasterPos, path);
                return true;
            }
            return false;
        }
        case RPG_DO_GATHER:
        {
            botAI->rpgInfo.ChangeToDoGather();
            return true;
        }
        case RPG_IDLE:
        {
            botAI->rpgInfo.ChangeToIdle();
            return true;
        }
        case RPG_REST:
        {
            botAI->rpgInfo.ChangeToRest();
            bot->SetStandState(UNIT_STAND_STATE_SIT);
            return true;
        }
        case RPG_OUTDOOR_PVP:
        {
            botAI->rpgInfo.ChangeToOutdoorPvp();
            return true;
        }
        default:
        {
            botAI->rpgInfo.ChangeToRest();
            bot->SetStandState(UNIT_STAND_STATE_SIT);
            return true;
        }
    }
    return false;
}

bool NewRpgBaseAction::CheckRpgStatusAvailable(NewRpgStatus status)
{
    switch (status)
    {
        case RPG_IDLE:
        case RPG_REST:
            return true;
        case RPG_WANDER_RANDOM:
        {
            Unit* target = AI_VALUE(Unit*, "grind target");
            return target != nullptr;
        }
        case RPG_GO_GRIND:
        {
            WorldPosition pos = SelectRandomGrindPos(bot);
            return pos != WorldPosition();
        }
        case RPG_GO_CAMP:
        {
            WorldPosition pos = SelectRandomCampPos(bot);
            return pos != WorldPosition();
        }
        case RPG_WANDER_NPC:
        {
            GuidVector possibleTargets = AI_VALUE(GuidVector, "possible new rpg targets");
            return possibleTargets.size() >= 3;
        }
        case RPG_DO_QUEST:
        {
            std::vector<uint32> availableQuests;
            for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            {
                uint32 questId = bot->GetQuestSlotQuestId(slot);
                if (botAI->lowPriorityQuest.find(questId) != botAI->lowPriorityQuest.end())
                    continue;

                std::vector<POIInfo> poiInfo;
                if (GetQuestPOIPosAndObjectiveIdx(questId, poiInfo, true))
                {
                    return true;
                }
            }
            return false;
        }
        case RPG_DO_GATHER:
        {
            if (!botAI->HasSkill(SKILL_HERBALISM) && !botAI->HasSkill(SKILL_MINING))
                return false;

            // No point farming with (nearly) full bags - the loot pipeline
            // can't store the harvest (see StoreLootAction).
            if (AI_VALUE(uint8, "bag space") > 80)
                return false;

            return sGatherNodeMgr.HasUsableNodes(bot);
        }
        case RPG_TRAVEL_FLIGHT:
        {
            uint32 flightMasterEntry = 0;
            WorldPosition flightMasterPos;
            std::vector<uint32> path;
            return SelectRandomFlightTaxiNode(flightMasterEntry, flightMasterPos, path);
        }
        case RPG_OUTDOOR_PVP:
        {
            if (!bot->IsPvP())
                return false;
            uint32 zoneId = bot->GetZoneId();
            if (zoneId == AREA_NAGRAND)
                return false;

            OutdoorPvP* outdoorPvP = sOutdoorPvPMgr->GetOutdoorPvPToZoneId(zoneId);
            return outdoorPvP != nullptr;
        }
        default:
            return false;
    }
    return false;
}
