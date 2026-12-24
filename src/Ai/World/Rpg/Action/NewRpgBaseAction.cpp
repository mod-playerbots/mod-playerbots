/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NewRpgBaseAction.h"
#include "BroadcastHelper.h"
#include "ChatHelper.h"
#include "Creature.h"
#include "CreatureData.h"
#include "DBCStores.h"
#include "DatabaseEnv.h"
#include "GameObject.h"
#include "GameObjectData.h"
#include "GatherNodeMgr.h"
#include "GossipDef.h"
#include "GridDefines.h"
#include "GridTerrainData.h"
#include "IVMapMgr.h"
#include "NewRpgHelpers.h"
#include "NewRpgInfo.h"
#include "QuestLevelRules.h"
#include "QuestPoiZStore.h"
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
#include "PoolMgr.h"
#include "Position.h"
#include "QuestDef.h"
#include "QuestPackets.h"
#include "QueryResult.h"
#include "Random.h"
#include "RandomPlayerbotMgr.h"
#include "SharedDefines.h"
#include "StatsWeightCalculator.h"
#include "Timer.h"
#include "TravelMgr.h"
#include "TravelNode.h"
#include "G3D/Vector2.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <set>
#include <shared_mutex>

namespace
{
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

    if (object->IsGameObject() && !object->ToGameObject()->isSpawned())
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

namespace
{
bool LongRangeTravelEnabled()
{
    if (!sPlayerbotAIConfig.EnableTravelNodes)
        return false;

    // The debug add and remove commands change the node vector under the graph mutex.
    std::shared_lock<std::shared_timed_mutex> guard(sTravelNodeMap.m_nMapMtx, std::try_to_lock);
    return guard.owns_lock() && !sTravelNodeMap.getNodes().empty();
}

bool IsDestinationAllowed(Player* bot, uint32 mapId, float x, float y, float z)
{
    if (!sMapStore.LookupEntry(mapId) || !Acore::IsValidMapCoord(x, y, z))
        return false;

    if (LongRangeTravelEnabled())
        return true;

    if (mapId != bot->GetMapId())
        return false;

    if (bot->GetDistance2d(x, y) >= 1500.0f)
        return false;

    return bot->GetZoneId() == bot->GetMap()->GetZoneId(bot->GetPhaseMask(), x, y, z);
}

// Spawn positions for one creature/gameobject entry, built once from the core spawn stores.
// Quest objectives and quest-ender relations are read live from ObjectMgr on every lookup, so
// .reload quest_template / creature_questender / gameobject_questender take effect without
// rebuilding this index; only the spawn stores themselves are snapshotted.
struct QuestSpawn
{
    WorldPosition pos;
    uint32 phaseMask;
    uint8 spawnMask;
    ObjectGuid::LowType spawnId;
    bool gameObject;
};

using QuestSpawnMap = std::unordered_map<int32, std::vector<QuestSpawn>>;

QuestSpawnMap const& GetQuestSpawnMap()
{
    static QuestSpawnMap const spawns = []()
    {
        QuestSpawnMap result;

        // key: creature entry, or negative gameobject entry (QuestValues convention)
        for (auto const& spawnPair : sObjectMgr->GetAllCreatureData())
        {
            CreatureData const& creatureData = spawnPair.second;
            for (uint32 entry : {creatureData.id, creatureData.id2, creatureData.id3})
            {
                if (!entry)
                    continue;

                result[int32(entry)].push_back(
                    {{creatureData.mapid, creatureData.posX, creatureData.posY, creatureData.posZ},
                     creatureData.phaseMask,
                     creatureData.spawnMask,
                     creatureData.spawnId,
                     false});
            }
        }

        for (auto const& spawnPair : sObjectMgr->GetAllGOData())
        {
            GameObjectData const& goData = spawnPair.second;
            result[-int32(goData.id)].push_back({{goData.mapid, goData.posX, goData.posY, goData.posZ},
                                                 goData.phaseMask,
                                                 goData.spawnMask,
                                                 goData.spawnId,
                                                 true});
        }

        return result;
    }();

    return spawns;
}

bool IsSpawnVisibleTo(Player* bot, QuestSpawn const& spawn)
{
    bool const sameMap = spawn.pos.GetMapId() == bot->GetMapId();
    if (!sameMap && !LongRangeTravelEnabled())
        return false;

    // A zero spawn mask never loads for any difficulty, so the bitwise test filters it out. A zero
    // phase mask is normalized to 1 by the core on load (creatures and gameobjects alike).
    if (!(spawn.phaseMask & bot->GetPhaseMask()))
        return false;

    // World maps use spawn mode 0. A destination map is not loaded until the bot arrives, so its
    // live spawn group and pool state is checked on arrival.
    uint32 const spawnMode = sameMap ? bot->GetMap()->GetSpawnMode() : 0;
    if (!(spawn.spawnMask & (1u << spawnMode)))
        return false;

    // `.reload spawn_group` and deletes can change the live record after the index is built.
    uint32 poolId;
    uint32 spawnGroupId;
    if (spawn.gameObject)
    {
        GameObjectData const* data = sObjectMgr->GetGameObjectData(spawn.spawnId);
        if (!data)
            return false;
        poolId = data->poolId;
        spawnGroupId = data->spawnGroupId;
    }
    else
    {
        CreatureData const* data = sObjectMgr->GetCreatureData(spawn.spawnId);
        if (!data)
            return false;
        poolId = data->poolId;
        spawnGroupId = data->spawnGroupId;
    }

    if (!sameMap)
        return true;

    if (spawnGroupId && !bot->GetMap()->IsSpawnGroupActive(spawnGroupId))
        return false;

    // A pooled spawn can be the inactive member of its pool (e.g. one of Masophet's two spawns).
    uint32 const spawnId = uint32(spawn.spawnId);
    if (poolId)
    {
        Map* map = bot->GetMap();
        bool const spawned = spawn.gameObject
                                 ? map->GetPoolData().IsSpawnedObject<GameObject>(spawnId)
                                 : map->GetPoolData().IsSpawnedObject<Creature>(spawnId);
        if (!spawned)
            return false;
    }

    return true;
}

bool IsSpawnDestinationAllowed(Player* bot, QuestSpawn const& spawn)
{
    return IsDestinationAllowed(bot, spawn.pos.GetMapId(), spawn.pos.GetPositionX(), spawn.pos.GetPositionY(),
                                spawn.pos.GetPositionZ());
}

// Quest -> area triggers. ObjectMgr indexes trigger -> quest only, so keep the reverse mapping
// built once at startup. A quest can have several triggers (quest 984 has three); keeping them
// all lets the resolver pick the one nearest the POI instead of the last row in the table.
std::unordered_map<uint32, std::vector<uint32>> const& GetQuestAreaTriggerMap()
{
    static auto const map = []()
    {
        std::unordered_map<uint32, std::vector<uint32>> result;
        if (QueryResult rows = WorldDatabase.Query("SELECT id, quest FROM areatrigger_involvedrelation"))
            do
            {
                result[(*rows)[1].Get<uint32>()].push_back((*rows)[0].Get<uint32>());
            } while (rows->NextRow());
        return result;
    }();

    return map;
}

std::vector<uint32> const& GetQuestAreaTriggerIds(uint32 questId)
{
    static std::vector<uint32> const empty;
    auto const& map = GetQuestAreaTriggerMap();
    auto const itr = map.find(questId);
    return itr == map.end() ? empty : itr->second;
}
} // namespace

bool NewRpgBaseAction::GetQuestObjectivePositions(Player* bot, uint32 questId,
                                                  std::vector<QuestObjectivePosition>& outPositions, bool toComplete)
{
    outPositions.clear();

    QuestSpawnMap const& spawns = GetQuestSpawnMap();

    auto addEntry = [&](int32 entry, int32 objectiveIdx)
    {
        auto itr = spawns.find(entry);
        if (itr == spawns.end())
            return;

        for (QuestSpawn const& spawn : itr->second)
        {
            if (!IsSpawnVisibleTo(bot, spawn) || !IsSpawnDestinationAllowed(bot, spawn))
                continue;

            outPositions.push_back({objectiveIdx, spawn.pos, spawn.spawnId, spawn.gameObject});
        }
    };

    if (toComplete)
    {
        // Quest-ender relations are read live, so relation reloads apply immediately.
        for (auto const& relation : *sObjectMgr->GetCreatureQuestInvolvedRelationMap())
            if (relation.second == questId)
                addEntry(int32(relation.first), -1);

        for (auto const& relation : *sObjectMgr->GetGOQuestInvolvedRelationMap())
            if (relation.second == questId)
                addEntry(-int32(relation.first), -1);

        return !outPositions.empty();
    }

    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    auto statusItr = bot->getQuestStatusMap().find(questId);
    if (!quest || statusItr == bot->getQuestStatusMap().end())
        return false;

    QuestStatusData const& status = statusItr->second;

    for (uint8 slot = 0; slot < QUEST_OBJECTIVES_COUNT; ++slot)
    {
        int32 const entry = quest->RequiredNpcOrGo[slot];
        if (!entry || status.CreatureOrGOCount[slot] >= quest->RequiredNpcOrGoCount[slot])
            continue;

        addEntry(entry, int32(slot));
    }

    return !outPositions.empty();
}

bool NewRpgBaseAction::HasQuestDestination(uint32 questId)
{
    if (IsQuestTravelDeferred(questId))
        return false;

    QuestStatus const status = bot->GetQuestStatus(questId);
    if (status != QUEST_STATUS_COMPLETE && status != QUEST_STATUS_INCOMPLETE)
        return false;

    // Resolve only the destination type that matches the live status. An incomplete quest must
    // have an objective destination; a complete quest must have a turn-in destination.
    bool const toComplete = status == QUEST_STATUS_COMPLETE;

    std::vector<QuestObjectivePosition> positions;
    if (GetQuestObjectivePositions(bot, questId, positions, toComplete))
    {
        if (!toComplete)
            return true;

        // A loaded ender that is dead or no longer ends this quest is not usable. An unloaded
        // ender stays eligible; it is re-checked on arrival.
        for (QuestObjectivePosition const& candidate : positions)
        {
            WorldObject* ender = FindLoadedSpawn(bot, candidate);
            if (!ender)
                return true;

            if (NewRpgHelpers::IsQuestEnder(ender, questId) &&
                NewRpgHelpers::CanInteractWithQuestGiver(bot, ender))
                return true;
        }
    }

    std::vector<POIInfo> poiInfo;
    return GetQuestPOIPosAndObjectiveIdx(questId, poiInfo, toComplete);
}

WorldObject* NewRpgBaseAction::FindLoadedSpawn(Player* bot, QuestObjectivePosition const& candidate)
{
    Map* map = bot->GetMap();
    if (!map || candidate.pos.GetMapId() != map->GetId())
        return nullptr;

    if (candidate.gameObject)
    {
        GameObject* fallback = nullptr;
        auto bounds = map->GetGameObjectBySpawnIdStore().equal_range(candidate.spawnId);
        for (auto itr = bounds.first; itr != bounds.second; ++itr)
        {
            if (!itr->second || !itr->second->IsInWorld() ||
                !(itr->second->GetPhaseMask() & bot->GetPhaseMask()))
                continue;

            if (itr->second->isSpawned())
                return itr->second;
            if (!fallback)
                fallback = itr->second;
        }

        return fallback;
    }

    auto bounds = map->GetCreatureBySpawnIdStore().equal_range(candidate.spawnId);
    for (auto itr = bounds.first; itr != bounds.second; ++itr)
        if (itr->second && itr->second->IsInWorld() && (itr->second->GetPhaseMask() & bot->GetPhaseMask()))
            return itr->second;

    return nullptr;
}

bool NewRpgBaseAction::CanTravelToDestination(WorldPosition const& dest)
{
    if (dest.GetMapId() == bot->GetMapId())
        return true;

    if (!LongRangeTravelEnabled())
        return false;

    WorldPosition botPos(bot);
    return !sTravelNodeMap.GetFullPath(botPos, dest, bot).empty();
}

bool NewRpgBaseAction::IsQuestTravelDeferred(uint32 questId)
{
    auto itr = botAI->questTravelRetryAfter.find(questId);
    if (itr == botAI->questTravelRetryAfter.end())
        return false;

    if (itr->second > time(nullptr))
        return true;

    botAI->questTravelRetryAfter.erase(itr);
    return false;
}

void NewRpgBaseAction::DeferQuestTravel(uint32 questId)
{
    constexpr uint32 QUEST_TRAVEL_RETRY_SECONDS = 60;
    botAI->questTravelRetryAfter[questId] = time(nullptr) + QUEST_TRAVEL_RETRY_SECONDS;
    LOG_DEBUG("playerbots", "[New RPG] {} defer quest {} travel for {}s", bot->GetName(), questId,
              QUEST_TRAVEL_RETRY_SECONDS);
}

void NewRpgBaseAction::WarmUpQuestObjectiveSpawnIndex()
{
    // Force the one-time builds on the world thread during startup instead of on a map thread
    // when the first questing bot resolves a destination.
    (void)GetQuestSpawnMap();
    (void)GetQuestAreaTriggerMap();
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
        if (!quest)
            continue;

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
            if (!quest)
                continue;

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
        if (!worstQuest || !dropSlot(worstSlot, worstQuest, QuestDropReason::LogFull))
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

    if (object->IsGameObject() && !object->ToGameObject()->isSpawned())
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

bool NewRpgBaseAction::GetQuestPOIPosAndObjectiveIdx(uint32 questId, std::vector<POIInfo>& poiInfo, bool toComplete)
{
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    if (!quest)
        return false;

    QuestStatusData const& q_status = bot->getQuestStatusMap().at(questId);
    std::vector<uint32> const& triggerIds = GetQuestAreaTriggerIds(questId);
    bool const baseExplore = !triggerIds.empty() || !quest->GetAreaDescription().empty();

    auto addTriggerDestinations = [&]()
    {
        for (uint32 id : triggerIds)
        {
            AreaTrigger const* trigger = sObjectMgr->GetAreaTrigger(id);
            if (!trigger)
                continue;

            // The startup reverse index can be stale after a reload; keep only live relations.
            if (sObjectMgr->GetQuestForAreaTrigger(id) != questId)
                continue;

            if (!IsDestinationAllowed(bot, trigger->map, trigger->x, trigger->y, trigger->z))
                continue;

            bool const duplicate = std::any_of(poiInfo.begin(), poiInfo.end(), [&](POIInfo const& existing)
                                               { return existing.triggerId == trigger->entry; });
            if (duplicate)
                continue;

            POIInfo info;
            info.objectiveIdx = QUEST_OBJECTIVE_EXPLORE;
            info.mapId = trigger->map;
            info.pos = {trigger->x, trigger->y};
            info.z = trigger->z;
            info.triggerId = trigger->entry;
            info.hasBakedZ = true;

            poiInfo.push_back(info);
        }
    };

    QuestPOIVector const* poiVector = sObjectMgr->GetQuestPOIVector(questId);
    std::set<int32> realPoiObjectives;
    if (poiVector)
        for (QuestPOI const& poi : *poiVector)
            realPoiObjectives.insert(poi.ObjectiveIndex);
    bool const hasExplorePoi = realPoiObjectives.count(QUEST_OBJECTIVE_EXPLORE) > 0;
    bool const isExplore = baseExplore || hasExplorePoi;

    auto triggerForPoi = [&](uint32 mapId, float x, float y) -> AreaTrigger const*
    {
        AreaTrigger const* best = nullptr;
        float bestDistance = std::numeric_limits<float>::max();
        for (uint32 id : triggerIds)
        {
            AreaTrigger const* trigger = sObjectMgr->GetAreaTrigger(id);
            if (!trigger || trigger->map != mapId)
                continue;

            if (sObjectMgr->GetQuestForAreaTrigger(id) != questId)
                continue;

            float const dx = trigger->x - x;
            float const dy = trigger->y - y;
            float const distance = dx * dx + dy * dy;
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = trigger;
            }
        }
        return best;
    };

    auto triggerAtPoint = [&](uint32 mapId, float x, float y, float z) -> AreaTrigger const*
    {
        AreaTrigger const* best = nullptr;
        float bestDistance = std::numeric_limits<float>::max();
        for (uint32 id : triggerIds)
        {
            AreaTrigger const* trigger = sObjectMgr->GetAreaTrigger(id);
            if (!trigger || trigger->map != mapId)
                continue;

            if (sObjectMgr->GetQuestForAreaTrigger(id) != questId)
                continue;

            if (!NewRpgHelpers::IsPositionInAreaTrigger(trigger, x, y, z))
                continue;

            float const dx = trigger->x - x;
            float const dy = trigger->y - y;
            float const dz = trigger->z - z;
            float const distance = dx * dx + dy * dy + dz * dz;
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = trigger;
            }
        }
        return best;
    };

    auto hasLiveTrigger = [&]() -> bool
    {
        for (uint32 id : triggerIds)
            if (sObjectMgr->GetAreaTrigger(id) && sObjectMgr->GetQuestForAreaTrigger(id) == questId)
                return true;

        return false;
    };

    auto resolveTerrain = [&](float x, float y, int32 objectiveIdx, uint32 poiId,
                              uint32 mapId) -> std::optional<POIInfo>
    {
        // Terrain queries use the current map object; other maps need baked XYZ or a spawn/trigger.
        if (mapId != bot->GetMapId())
            return std::nullopt;

        // Reject a distant POI before the terrain lookup when travel nodes are disabled:
        // GetHeight/GetWaterLevel can load terrain, collision and navmesh files on a cold grid.
        float const distance2d = bot->GetDistance2d(x, y);
        if (!LongRangeTravelEnabled() && distance2d >= 1500.0f)
            return std::nullopt;

        // Far terrain fallback must not load an unloaded grid on the map thread.
        if (distance2d >= 1500.0f && !bot->GetMap()->IsGridLoaded(x, y))
            return std::nullopt;

        POIInfo info;
        info.objectiveIdx = objectiveIdx;
        info.poiId = poiId;
        info.mapId = mapId;
        info.pos = {x, y};
        info.z = std::max(bot->GetMap()->GetHeight(x, y, MAX_HEIGHT), bot->GetMap()->GetWaterLevel(x, y));

        if (info.z == INVALID_HEIGHT || info.z == VMAP_INVALID_HEIGHT_VALUE)
            return std::nullopt;

        if (!IsDestinationAllowed(bot, info.mapId, info.pos.x, info.pos.y, info.z))
            return std::nullopt;

        return info;
    };

    // Resolve one POI to its final destination: the baked XYZ candidate if available, otherwise
    // the weighted-average outline x/y with the terrain height.
    auto resolvePoi = [&](QuestPOI const& qPoi) -> std::optional<POIInfo>
    {
        bool const hasOutline = !qPoi.points.empty();
        float dx = 0, dy = 0;
        if (hasOutline)
        {
            std::vector<float> weights = GenerateRandomWeights(qPoi.points.size());
            for (size_t i = 0; i < qPoi.points.size(); i++)
            {
                QuestPOIPoint const& point = qPoi.points[i];
                dx += point.x * weights[i];
                dy += point.y * weights[i];
            }
        }

        uint32 const mapId = qPoi.MapId;
        POIInfo info;
        info.objectiveIdx = qPoi.ObjectiveIndex;
        info.mapId = mapId;
        info.poiId = qPoi.Id;

        AreaTrigger const* trigger = hasOutline ? triggerForPoi(mapId, dx, dy) : nullptr;
        if (isExplore && qPoi.ObjectiveIndex == QUEST_OBJECTIVE_EXPLORE && trigger)
        {
            // The POI outline is usually wider than the area trigger. Use the walkable sample
            // nearest the trigger center only when it lies inside the trigger volume; a sample from
            // a second outline POI (e.g. quest 76's POI 2, ~110 yd out) would strand the bot outside
            // the trigger, so fall back to the trigger center.
            float wx = 0.0f, wy = 0.0f, wz = 0.0f;
            auto findSample = [&](float margin)
            {
                return QuestPoiZStore::Instance().FindNearestWalkablePoint(
                    questId, qPoi.Id, qPoi.ObjectiveIndex, mapId, trigger->x, trigger->y, wx, wy, wz,
                    [&](float x, float y, float z)
                    {
                        return NewRpgHelpers::IsPositionInAreaTrigger(trigger, x, y, z, margin) &&
                               IsDestinationAllowed(bot, mapId, x, y, z);
                    });
            };

            // Prefer a sample with a one-yard inset, but keep a sample that is still inside the
            // actual volume rather than falling back to an unverified trigger center.
            bool const insideTrigger = findSample(-1.0f) || findSample(0.0f);

            info.triggerId = trigger->entry;
            if (insideTrigger)
            {
                info.pos = {wx, wy};
                info.z = wz;
                info.hasBakedZ = true;
            }
            else
            {
                info.pos = {trigger->x, trigger->y};
                info.z = trigger->z;
                info.hasBakedZ = false;
            }
        }
        else
        {
            // Try every ranked baked XYZ candidate: a rejected point must not suppress another
            // candidate. Prefer a candidate on the bot's current map, then fall back to terrain.
            bool bakedResolved = false;
            POIInfo chosen = info;
            for (QuestPoiZCandidate const* baked :
                 QuestPoiZStore::Instance().LookupAll(questId, qPoi.Id, qPoi.ObjectiveIndex))
            {
                if (!Acore::IsValidMapCoord(baked->x, baked->y, baked->z))
                    continue;

                POIInfo candidate = info;
                candidate.mapId = baked->mapId;
                candidate.pos = {baked->x, baked->y};
                candidate.hasBakedZ = true;
                candidate.z = baked->z;

                if (!IsDestinationAllowed(bot, candidate.mapId, candidate.pos.x, candidate.pos.y, candidate.z))
                    continue;

                if (!bakedResolved)
                {
                    chosen = candidate;
                    bakedResolved = true;
                }
                if (candidate.mapId == bot->GetMapId())
                {
                    chosen = candidate;
                    break;
                }
            }
            if (bakedResolved)
                info = chosen;
            else if (hasOutline)
                return resolveTerrain(dx, dy, qPoi.ObjectiveIndex, qPoi.Id, mapId);
            else
                return std::nullopt;
        }

        if (isExplore && qPoi.ObjectiveIndex == QUEST_OBJECTIVE_EXPLORE && !info.triggerId)
        {
            if (AreaTrigger const* exploreTrigger = triggerAtPoint(info.mapId, info.pos.x, info.pos.y, info.z))
                info.triggerId = exploreTrigger->entry;
            else if (hasLiveTrigger())
                return std::nullopt;
        }

        if (!IsDestinationAllowed(bot, info.mapId, info.pos.x, info.pos.y, info.z))
            return std::nullopt;

        return info;
    };

    auto addSyntheticCandidates = [&](int32 objectiveIdx)
    {
        for (QuestPoiZCandidate const* baked :
             QuestPoiZStore::Instance().LookupAll(questId, QUEST_POI_SYNTHETIC_ID, objectiveIdx))
        {
            if (!Acore::IsValidMapCoord(baked->x, baked->y, baked->z))
                continue;
            if (!IsDestinationAllowed(bot, baked->mapId, baked->x, baked->y, baked->z))
                continue;

            POIInfo info;
            info.objectiveIdx = objectiveIdx;
            info.poiId = QUEST_POI_SYNTHETIC_ID;
            info.mapId = baked->mapId;
            info.pos = {baked->x, baked->y};
            info.z = baked->z;
            info.hasBakedZ = true;

            if (objectiveIdx == QUEST_OBJECTIVE_EXPLORE)
            {
                if (AreaTrigger const* exploreTrigger = triggerAtPoint(info.mapId, info.pos.x, info.pos.y, info.z))
                    info.triggerId = exploreTrigger->entry;
                else if (hasLiveTrigger())
                    continue;
            }

            bool const duplicate = std::any_of(poiInfo.begin(), poiInfo.end(), [&](POIInfo const& existing)
            {
                return existing.objectiveIdx == objectiveIdx && existing.mapId == info.mapId &&
                       std::abs(existing.pos.x - info.pos.x) <= 0.5f &&
                       std::abs(existing.pos.y - info.pos.y) <= 0.5f &&
                       std::abs(existing.z - info.z) <= 1.0f;
            });
            if (duplicate)
                continue;

            poiInfo.push_back(info);
        }
    };

    if (toComplete && q_status.Status == QUEST_STATUS_COMPLETE)
    {
        bool anyRealTurnInPoi = false;
        if (poiVector)
        {
            for (QuestPOI const& qPoi : *poiVector)
            {
                // not the poi pos to reward quest
                if (qPoi.ObjectiveIndex != -1)
                    continue;

                if (!LongRangeTravelEnabled() && qPoi.MapId != bot->GetMapId())
                    continue;

                anyRealTurnInPoi = true;
                if (std::optional<POIInfo> info = resolvePoi(qPoi))
                    poiInfo.push_back(*info);
            }
        }
        if (!anyRealTurnInPoi)
            addSyntheticCandidates(-1);

        return !poiInfo.empty();
    }

    if (q_status.Status != QUEST_STATUS_INCOMPLETE)
        return false;

    // Get incomplete quest objective index (0..3 NpcOrGo, 4..9 RequiredItemId, 10..13 ItemDrop).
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
    for (int i = 0; i < QUEST_SOURCE_ITEM_IDS_COUNT; i++)
    {
        uint32 itemId = quest->ItemDrop[i];
        if (!itemId || itemId == quest->GetSrcItemId())
            continue;

        // The client treats a source item objective as pending while the item is missing from
        // the bags (ComputeBlobQuestObjectives bits 10..13).
        if (bot->GetItemCount(itemId, false) == 0)
            incompleteObjectiveIdx.push_back(QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT + i);
    }

    bool const explorePending = isExplore && !q_status.Explored;

    // Real quest_poi rows.
    if (poiVector)
    {
        for (QuestPOI const& qPoi : *poiVector)
        {
            if (!LongRangeTravelEnabled() && qPoi.MapId != bot->GetMapId())
                continue;

            if (qPoi.ObjectiveIndex == QUEST_OBJECTIVE_EXPLORE)
            {
                if (!explorePending)
                    continue;

                if (std::optional<POIInfo> info = resolvePoi(qPoi))
                    poiInfo.push_back(*info);
                continue;
            }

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

            if (std::optional<POIInfo> info = resolvePoi(qPoi))
                poiInfo.push_back(*info);
        }
    }

    // Keep trigger destinations even when a remote explore POI resolved. The POI may fail the
    // route check later, and a local trigger can still be reachable.
    if (explorePending)
        addTriggerDestinations();

    // Synthetic objective candidates for objectives with no quest_poi row.
    for (int32 objective : incompleteObjectiveIdx)
        if (!realPoiObjectives.count(objective))
            addSyntheticCandidates(objective);
    if (explorePending && !realPoiObjectives.count(QUEST_OBJECTIVE_EXPLORE))
        addSyntheticCandidates(QUEST_OBJECTIVE_EXPLORE);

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

bool NewRpgBaseAction::SelectRandomFlightTaxiNode(uint32& flightMasterEntry, WorldPosition& flightMasterPos, std::vector<uint32>& path)
{
    TravelMgr::FlightMasterInfo const* info = sTravelMgr.GetNearestFlightMasterInfo(bot);
    if (!info)
        return false;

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
                if (!questId || botAI->lowPriorityQuest.find(questId) != botAI->lowPriorityQuest.end())
                    continue;

                if (HasQuestDestination(questId))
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
                    botAI->rpgInfo.ChangeToDoQuest(questId);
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
            if (SelectRandomFlightTaxiNode(flightMasterEntry, flightMasterPos, path))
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
            for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            {
                uint32 questId = bot->GetQuestSlotQuestId(slot);
                if (!questId || botAI->lowPriorityQuest.find(questId) != botAI->lowPriorityQuest.end())
                    continue;

                if (HasQuestDestination(questId))
                    return true;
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
