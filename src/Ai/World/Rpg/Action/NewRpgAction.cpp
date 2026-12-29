/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NewRpgAction.h"
#include "AreaDefines.h"
#include "BroadcastHelper.h"
#include "ChatHelper.h"
#include "CreatureData.h"
#include "DBCStores.h"
#include "G3D/Vector2.h"
#include "GameObjectData.h"
#include "GossipDef.h"
#include "IVMapMgr.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "NewRpgHelpers.h"
#include "NewRpgInfo.h"
#include "NewRpgStrategy.h"
#include "Object.h"
#include "ObjectAccessor.h"
#include "ObjectDefines.h"
#include "ObjectGuid.h"
#include "ObjectMgr.h"
#include "Opcodes.h"
#include "PathGenerator.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotTextMgr.h"
#include "Playerbots.h"
#include "PoolMgr.h"
#include "QuestDef.h"
#include "Random.h"
#include "SharedDefines.h"
#include "Timer.h"
#include "TravelMgr.h"
#include "WaypointMovementGenerator.h"
#include <cmath>
#include <cstdlib>
#include <limits>
#include <optional>
#include <utility>

namespace
{
constexpr uint32 MAX_REMOTE_ROUTE_CHECKS = 5;
constexpr uint32 ROUTE_FAIL_TIMEOUT_MS = 5000;
constexpr float DESTINATION_ARRIVAL_DISTANCE = 10.0f;

std::pair<int32, uint32> ObjectiveSignature(Quest const* quest, int32 objectiveIdx)
{
    if (!quest)
        return {0, 0};

    if (objectiveIdx >= 0 && objectiveIdx < QUEST_OBJECTIVES_COUNT)
        return {quest->RequiredNpcOrGo[objectiveIdx], quest->RequiredNpcOrGoCount[objectiveIdx]};

    if (objectiveIdx >= QUEST_OBJECTIVES_COUNT &&
        objectiveIdx < QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT)
    {
        int32 const itemIdx = objectiveIdx - QUEST_OBJECTIVES_COUNT;
        return {int32(quest->RequiredItemId[itemIdx]), quest->RequiredItemCount[itemIdx]};
    }

    if (objectiveIdx >= QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT &&
        objectiveIdx < QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT + QUEST_SOURCE_ITEM_IDS_COUNT)
    {
        int32 const idx = objectiveIdx - QUEST_OBJECTIVES_COUNT - QUEST_ITEM_OBJECTIVES_COUNT;
        uint32 const qty = quest->ItemDropQuantity[idx] ? quest->ItemDropQuantity[idx] : 1u;
        return {int32(quest->ItemDrop[idx]), qty};
    }

    return {0, 0};
}

bool IsSpawnActive(Player* bot, ObjectGuid::LowType spawnId, bool gameObject)
{
    Map* map = bot->GetMap();
    if (!map || !spawnId)
        return false;

    if (gameObject)
    {
        GameObjectData const* data = sObjectMgr->GetGameObjectData(spawnId);
        if (!data || data->mapid != map->GetId())
            return false;
        if (data->spawnGroupId && !map->IsSpawnGroupActive(data->spawnGroupId))
            return false;
        if (data->poolId && !map->GetPoolData().IsSpawnedObject<GameObject>(uint32(spawnId)))
            return false;
    }
    else
    {
        CreatureData const* data = sObjectMgr->GetCreatureData(spawnId);
        if (!data || data->mapid != map->GetId())
            return false;
        if (data->spawnGroupId && !map->IsSpawnGroupActive(data->spawnGroupId))
            return false;
        if (data->poolId && !map->GetPoolData().IsSpawnedObject<Creature>(uint32(spawnId)))
            return false;
    }

    return true;
}

void SetObjectiveSignature(NewRpgInfo::DoQuest& data, Quest const* quest)
{
    auto const signature = ObjectiveSignature(quest, data.objectiveIdx);
    data.objectiveEntry = signature.first;
    data.objectiveCount = signature.second;
}

bool ObjectiveChanged(NewRpgInfo::DoQuest const& data, Quest const* quest)
{
    auto const signature = ObjectiveSignature(quest, data.objectiveIdx);
    return signature.first != data.objectiveEntry || signature.second != data.objectiveCount;
}

enum class QuestRouteScope : uint8
{
    ObjectiveSpawn,
    ObjectivePoi,
    EnderSpawn,
    EnderPoi,
};

uint32& RouteCursor(PlayerbotAI* botAI, uint32 questId, QuestRouteScope scope)
{
    uint64 const key = (uint64(questId) << 2) | uint64(scope);
    return botAI->questTravelRouteCursors[key];
}

struct QuestPositionChoice
{
    QuestObjectivePosition const* best = nullptr;
    float distance = std::numeric_limits<float>::max();
    bool unreachable = false;
    bool hasRemoteCandidates = false;
};

template <typename SkipFn, typename TravelFn>
QuestPositionChoice SelectQuestPosition(std::vector<QuestObjectivePosition> const& candidates, WorldPosition botPos,
                                        SkipFn&& skip, TravelFn&& canTravel, bool remotePass,
                                        uint32* routeBudget = nullptr, uint32* routeCursor = nullptr)
{
    QuestPositionChoice choice;
    std::vector<QuestObjectivePosition const*> remoteCandidates;

    for (QuestObjectivePosition const& candidate : candidates)
    {
        if (skip(candidate))
            continue;

        if (candidate.pos.GetMapId() != botPos.GetMapId())
        {
            if (remotePass)
                remoteCandidates.push_back(&candidate);
            else
                choice.hasRemoteCandidates = true;
            continue;
        }

        if (remotePass)
            continue;

        float const distance = botPos.distance(candidate.pos);
        if (distance < choice.distance)
        {
            choice.distance = distance;
            choice.best = &candidate;
        }
    }

    if (!remotePass || remoteCandidates.empty())
        return choice;

    choice.hasRemoteCandidates = true;
    if (!routeBudget || !routeCursor || !*routeBudget)
        return choice;

    uint32 const count = static_cast<uint32>(remoteCandidates.size());
    uint32 const start = *routeCursor % count;
    uint32 checked = 0;
    while (checked < count && *routeBudget > 0)
    {
        QuestObjectivePosition const* candidate = remoteCandidates[(start + checked) % count];
        ++checked;
        --(*routeBudget);

        if (!canTravel(candidate->pos))
        {
            choice.unreachable = true;
            continue;
        }

        choice.best = candidate;
        choice.distance = botPos.distance(candidate->pos);
        break;
    }
    *routeCursor = (start + checked) % count;
    return choice;
}

template <typename TravelFn>
std::optional<POIInfo> SelectRemotePoi(std::vector<POIInfo> const& remotePois, uint32& routeBudget, uint32& routeCursor,
                                       TravelFn&& canTravel)
{
    if (remotePois.empty() || routeBudget == 0)
        return std::nullopt;

    uint32 const count = static_cast<uint32>(remotePois.size());
    uint32 const start = routeCursor % count;
    uint32 checked = 0;
    while (checked < count && routeBudget > 0)
    {
        POIInfo const& candidate = remotePois[(start + checked) % count];
        ++checked;
        --routeBudget;

        WorldPosition const dest(candidate.mapId, candidate.pos.x, candidate.pos.y, candidate.z);
        if (!canTravel(dest))
            continue;

        routeCursor = (start + checked) % count;
        return candidate;
    }
    routeCursor = (start + checked) % count;
    return std::nullopt;
}
} // namespace

void TellRpgStatusAction::WhisperStatusChange(Player* owner, std::string const& statusName)
{
    std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
        RPG_STATUS_CHANGED_KEY, RPG_STATUS_CHANGED_DEFAULT,
        {{"%status", statusName}});
    bot->Whisper(msg, LANG_UNIVERSAL, owner);
}

bool TellRpgStatusAction::Execute(Event event)
{
    Player* owner = event.getOwner();
    if (!owner)
        return false;

    std::string const text = event.getParam();
    if (text.empty())
    {
        std::string out = botAI->rpgInfo.ToString();
        bot->Whisper(out.c_str(), LANG_UNIVERSAL, owner);
        return true;
    }

    Player* master = botAI->GetMaster();
    bool isMaster = master && master->GetGUID() == owner->GetGUID();
    bool isGM = owner->GetSession() && owner->GetSession()->GetSecurity() >= SEC_GAMEMASTER;
    if (!isMaster && !isGM)
    {
        std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
            "rpg_debug_permission_error",
            "Only your master or a GM can change my rpg status.", {});
        bot->Whisper(msg, LANG_UNIVERSAL, owner);
        return false;
    }

    std::string name = text;
    uint32 questId = 0;
    static std::string const doQuestPrefix = "do quest ";
    size_t doQuestPos = text.find(doQuestPrefix);
    if (doQuestPos != std::string::npos)
    {
        name = "do quest";
        std::string idStr = text.substr(doQuestPos + doQuestPrefix.length());
        try
        {
            questId = static_cast<uint32>(std::stoul(idStr));
        }
        catch (std::exception const&)
        {
            questId = 0;
        }
    }

    NewRpgStatus status = NewRpgInfo::StatusFromString(name);
    NewRpgInfo& info = botAI->rpgInfo;

    if (status == RPG_IDLE)
    {
        info.ChangeToIdle();
        WhisperStatusChange(owner, "IDLE");
        return true;
    }
    else if (status == RPG_REST)
    {
        info.ChangeToRest();
        bot->SetStandState(UNIT_STAND_STATE_SIT);
        WhisperStatusChange(owner, "REST");
        return true;
    }
    else if (status == RPG_WANDER_RANDOM)
    {
        info.ChangeToWanderRandom();
        WhisperStatusChange(owner, "WANDER_RANDOM");
        return true;
    }
    else if (status == RPG_WANDER_NPC)
    {
        info.ChangeToWanderNpc();
        WhisperStatusChange(owner, "WANDER_NPC");
        return true;
    }
    else if (status == RPG_GO_GRIND)
    {
        WorldPosition pos = SelectRandomGrindPos(bot);
        if (pos == WorldPosition())
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_no_grind_pos_error", "No grind position available.", {});
            bot->Whisper(msg, LANG_UNIVERSAL, owner);
            return false;
        }
        info.ChangeToGoGrind(pos);
        WhisperStatusChange(owner, "GO_GRIND");
        return true;
    }
    else if (status == RPG_GO_CAMP)
    {
        WorldPosition pos = SelectRandomCampPos(bot);
        if (pos == WorldPosition())
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_no_camp_pos_error", "No camp position available.", {});
            bot->Whisper(msg, LANG_UNIVERSAL, owner);
            return false;
        }
        info.ChangeToGoCamp(pos);
        WhisperStatusChange(owner, "GO_CAMP");
        return true;
    }
    else if (status == RPG_TRAVEL_FLIGHT)
    {
        uint32 flightMasterEntry = 0;
        WorldPosition flightMasterPos;
        std::vector<uint32> path;
        if (!SelectRandomFlightTaxiNode(flightMasterEntry, flightMasterPos, path))
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_no_flight_path_error", "No flight path available.", {});
            bot->Whisper(msg, LANG_UNIVERSAL, owner);
            return false;
        }
        info.ChangeToTravelFlight(flightMasterEntry, flightMasterPos, std::move(path));
        WhisperStatusChange(owner, "TRAVEL_FLIGHT");
        return true;
    }
    else if (status == RPG_OUTDOOR_PVP)
    {
        info.ChangeToOutdoorPvp();
        WhisperStatusChange(owner, "OUTDOOR_PVP");
        return true;
    }
    else if (status == RPG_DO_GATHER)
    {
        if (!botAI->HasSkill(SKILL_HERBALISM) && !botAI->HasSkill(SKILL_MINING))
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_gather_no_profession_error", "I have neither Herbalism nor Mining, so I can't gather.", {});
            bot->Whisper(msg, LANG_UNIVERSAL, owner);
            return false;
        }
        info.ChangeToDoGather();
        WhisperStatusChange(owner, "DO_GATHER");
        return true;
    }
    else if (status == RPG_DO_QUEST)
    {
        if (!questId)
        {
            for (uint8 slot = 0; slot < MAX_QUEST_LOG_SIZE; ++slot)
            {
                uint32 qid = bot->GetQuestSlotQuestId(slot);
                if (!qid)
                    continue;
                if (HasQuestDestination(qid))
                {
                    questId = qid;
                    break;
                }
            }
        }
        if (!questId)
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_no_quest_error", "No quest available; use 'do quest <id>'.", {});
            bot->Whisper(msg, LANG_UNIVERSAL, owner);
            return false;
        }
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        QuestStatus questStatus = bot->GetQuestStatus(questId);
        if (!quest || (questStatus != QUEST_STATUS_INCOMPLETE && questStatus != QUEST_STATUS_COMPLETE))
        {
            std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
                "rpg_invalid_quest_error", "Invalid quest %quest_id",
                {{"%quest_id", std::to_string(questId)}});
            bot->Whisper(msg, LANG_UNIVERSAL, owner);
            return false;
        }
        info.ChangeToDoQuest(questId);
        WhisperStatusChange(owner, "DO_QUEST " + std::to_string(questId));
        return true;
    }

    std::string msg = PlayerbotTextMgr::instance().GetBotTextOrDefault(
        "rpg_unknown_status_error",
        "Unknown rpg status. Options: idle, rest, wander random, wander npc, "
        "go grind, go camp, do quest [<id>], travel flight, outdoor pvp, do gather.", {});
    bot->Whisper(msg, LANG_UNIVERSAL, owner);
    return false;
}

bool StartRpgDoQuestAction::Execute(Event event)
{
    Player* owner = event.getOwner();
    if (!owner)
        return false;

    std::string const text = event.getParam();
    PlayerbotChatHandler ch(owner);
    uint32 questId = ch.extractQuestId(text);
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    if (quest)
    {
        botAI->rpgInfo.ChangeToDoQuest(questId);
        bot->Whisper("Start to do quest " + std::to_string(questId), LANG_UNIVERSAL, owner);
        return true;
    }
    bot->Whisper("Invalid quest " + text, LANG_UNIVERSAL, owner);
    return false;
}

bool NewRpgStatusUpdateAction::Execute(Event /*event*/)
{
    NewRpgInfo& info = botAI->rpgInfo;
    NewRpgStatus status = info.GetStatus();
    switch (status)
    {
        case RPG_IDLE:
            return RandomChangeStatus({RPG_GO_CAMP, RPG_GO_GRIND, RPG_WANDER_RANDOM, RPG_WANDER_NPC, RPG_DO_QUEST,
                                       RPG_TRAVEL_FLIGHT, RPG_REST, RPG_OUTDOOR_PVP, RPG_DO_GATHER});

        case RPG_GO_GRIND:
        {
            auto& data = std::get<NewRpgInfo::GoGrind>(info.data);
            WorldPosition& originalPos = data.pos;
            assert(data.pos != WorldPosition());
            // GO_GRIND -> WANDER_RANDOM
            if (bot->GetExactDist(originalPos) < 10.0f)
            {
                info.ChangeToWanderRandom();
                return true;
            }
            break;
        }
        case RPG_GO_CAMP:
        {
            auto& data = std::get<NewRpgInfo::GoCamp>(info.data);
            WorldPosition& originalPos = data.pos;
            assert(data.pos != WorldPosition());
            // GO_CAMP -> WANDER_NPC
            if (bot->GetExactDist(originalPos) < 10.0f)
            {
                info.ChangeToWanderNpc();
                return true;
            }
            break;
        }
        case RPG_WANDER_RANDOM:
        {
            // WANDER_RANDOM -> IDLE
            if (info.HasStatusPersisted(statusWanderRandomDuration))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_WANDER_NPC:
        {
            if (info.HasStatusPersisted(statusWanderNpcDuration))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_DO_QUEST:
        {
            // DO_QUEST -> IDLE
            if (info.HasStatusPersisted(statusDoQuestDuration))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_TRAVEL_FLIGHT:
        {
            auto& data = std::get<NewRpgInfo::TravelFlight>(info.data);
            if (data.inFlight && !bot->IsInFlight())
            {
                if (AI_VALUE(ObjectGuid, "new rpg quest giver").IsEmpty())
                {
                    info.ChangeToIdle();
                    return true;
                }
            }
            break;
        }
        case RPG_REST:
        {
            // REST -> IDLE
            if (info.HasStatusPersisted(statusRestDuration))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_OUTDOOR_PVP:
        {
            if (info.HasStatusPersisted(statusOutDoorPvPDuration))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        case RPG_DO_GATHER:
        {
            // DO_GATHER -> IDLE
            if (info.HasStatusPersisted(statusDoGatherDuration))
            {
                info.ChangeToIdle();
                return true;
            }
            break;
        }
        default:
            break;
    }
    return false;
}

bool NewRpgGoGrindAction::Execute(Event /*event*/)
{
    if (SearchQuestGiverAndAcceptOrReward())
        return true;
    if (auto* data = std::get_if<NewRpgInfo::GoGrind>(&botAI->rpgInfo.data))
    {
        if (MoveFarTo(data->pos))
            return true;
        // Small nudge so the next tick's MoveFarTo starts from a
        // slightly different position. Kept small so it doesn't look
        // like the bot is abandoning its destination.
        return MoveRandomNear(10.0f);
    }

    return false;
}

bool NewRpgGoCampAction::Execute(Event /*event*/)
{
    if (SearchQuestGiverAndAcceptOrReward())
        return true;

    if (auto* data = std::get_if<NewRpgInfo::GoCamp>(&botAI->rpgInfo.data))
    {
        if (MoveFarTo(data->pos))
            return true;
        return MoveRandomNear(10.0f);
    }

    return false;
}

bool NewRpgWanderRandomAction::Execute(Event /*event*/)
{
    if (SearchQuestGiverAndAcceptOrReward())
        return true;

    return MoveRandomNear();
}

bool NewRpgWanderNpcAction::Execute(Event /*event*/)
{
    if (SearchQuestGiverAndAcceptOrReward())
        return true;

    NewRpgInfo& info = botAI->rpgInfo;
    auto* dataPtr = std::get_if<NewRpgInfo::WanderNpc>(&info.data);
    if (!dataPtr)
        return false;
    auto& data = *dataPtr;
    if (!data.npcOrGo)
    {
        // Prefer a giver with something to accept or reward, else any nearby npc; none -> IDLE
        ObjectGuid npcOrGo = NewRpgHelpers::FindQuestGiver(botAI);
        if (npcOrGo.IsEmpty())
        {
            GuidVector possibleTargets = AI_VALUE(GuidVector, "possible new rpg targets");
            if (!possibleTargets.empty())
            {
                uint32 idx = urand(0, possibleTargets.size() - 1);
                WorldObject* object = ObjectAccessor::GetWorldObject(*bot, possibleTargets[idx]);
                if (object && object->IsInWorld())
                    npcOrGo = object->GetGUID();
            }
        }
        if (npcOrGo.IsEmpty())
        {
            info.ChangeToIdle();
            return true;
        }
        data.npcOrGo = npcOrGo;
        data.lastReach = 0;
        return true;
    }

    WorldObject* object = ObjectAccessor::GetWorldObject(*bot, data.npcOrGo);
    if (object && IsWithinInteractionDist(object))
    {
        if (!data.lastReach)
        {
            data.lastReach = getMSTime();
            if (bot->CanInteractWithQuestGiver(object))
                InteractWithNpcOrGameObjectForQuest(data.npcOrGo);

            if (Creature* creature = object->ToCreature())
            {
                constexpr uint32 MIN_VENDOR_BALANCE = 1000;  // 10 silver

                if (creature->HasNpcFlag(UNIT_NPC_FLAG_VENDOR) && AI_VALUE(bool, "can sell"))
                {
                    botAI->DoSpecificAction("sell", Event("sell", "vendor"), true);

                    // Buying sorts the vendor list through the weight calculator; skip it for
                    // bots without money for cheap consumables.
                    if (bot->GetMoney() >= MIN_VENDOR_BALANCE)
                        botAI->DoSpecificAction("buy", Event("buy", "vendor"), true);
                }

                if (creature->HasNpcFlag(UNIT_NPC_FLAG_REPAIR) && AI_VALUE(bool, "can repair"))
                    botAI->DoSpecificAction("repair", Event("repair"), true);
            }

            return true;
        }

        if (data.lastReach && GetMSTimeDiffToNow(data.lastReach) < npcStayTime)
            return false;

        // has reached the npc for more than `npcStayTime`, select the next target
        data.npcOrGo = ObjectGuid();
        data.lastReach = 0;
    }
    else
    {
        if (MoveWorldObjectTo(data.npcOrGo))
            return true;
        // NPC pathing failed (random offset in a wall, mmap hiccup, etc).
        // Take a small random step so the next tick retries from a
        // different spot instead of staring at the NPC from afar.
        return MoveRandomNear(15.0f);
    }

    return true;
}

bool NewRpgDoQuestAction::Execute(Event /*event*/)
{
    if (SearchQuestGiverAndAcceptOrReward())
        return true;

    NewRpgInfo& info = botAI->rpgInfo;
    auto* dataPtr = std::get_if<NewRpgInfo::DoQuest>(&info.data);
    if (!dataPtr)
        return false;
    auto& data = *dataPtr;
    uint32 questId = data.questId;
    uint8 questStatus = bot->GetQuestStatus(questId);
    switch (questStatus)
    {
        case QUEST_STATUS_INCOMPLETE:
            return DoIncompleteQuest(data);
        case QUEST_STATUS_COMPLETE:
            return DoCompletedQuest(data);
        default:
            break;
    }
    info.ChangeToIdle();
    return true;
}

bool NewRpgDoQuestAction::DoIncompleteQuest(NewRpgInfo::DoQuest& data)
{
    uint32 questId = data.questId;
    WorldPosition botPos(bot);
    if (data.pos != WorldPosition())
    {
        /// @TODO: extract to a new function
        int32 currentObjective = data.objectiveIdx;
        // check if the objective has completed
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest)
        {
            // .reload quest_template can free the template while the bot is travelling.
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            botAI->rpgInfo.ChangeToIdle();
            return false;
        }

        if (ObjectiveChanged(data, quest))
        {
            // .reload quest_template can replace the required entry/count behind the same slot.
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            data.objectiveEntry = 0;
            data.objectiveCount = 0;
            data.objectiveSpawnId = 0;
            data.objectiveIsGameObject = false;
            data.objectiveSpawnMissing = false;
            data.failedObjectiveSpawns.clear();
            data.exploreTriggerId = 0;
            data.exploreTriggerSent = false;
            data.exploreTriggerAttempts = 0;
            data.exploreTriggerRetryAt = 0;
            return true;
        }

        QuestStatusData const& q_status = bot->getQuestStatusMap().at(questId);
        bool completed = true;
        if (currentObjective == QUEST_OBJECTIVE_EXPLORE)
        {
            // Exploration completes through the area trigger, which sets Explored. Keep the
            // destination until then; a mixed explore+kill/collect quest then moves on to the rest.
            completed = q_status.Explored;
        }
        else if (currentObjective >= 0 && currentObjective < QUEST_OBJECTIVES_COUNT)
        {
            if (q_status.CreatureOrGOCount[currentObjective] < quest->RequiredNpcOrGoCount[currentObjective])
                completed = false;
        }
        else if (currentObjective >= QUEST_OBJECTIVES_COUNT &&
                 currentObjective < QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT)
        {
            if (q_status.ItemCount[currentObjective - QUEST_OBJECTIVES_COUNT] <
                quest->RequiredItemCount[currentObjective - QUEST_OBJECTIVES_COUNT])
                completed = false;
        }
        else if (currentObjective >= QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT &&
                 currentObjective < QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT + QUEST_SOURCE_ITEM_IDS_COUNT)
        {
            int32 const idx = currentObjective - QUEST_OBJECTIVES_COUNT - QUEST_ITEM_OBJECTIVES_COUNT;
            uint32 const itemId = quest->ItemDrop[idx];
            if (itemId && itemId != quest->GetSrcItemId() && bot->GetItemCount(itemId, false) == 0)
                completed = false;
        }
        // the current objective is completed, clear and find a new objective later
        if (completed)
        {
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            data.objectiveEntry = 0;
            data.objectiveCount = 0;
            data.objectiveSpawnId = 0;
            data.objectiveIsGameObject = false;
            data.objectiveSpawnMissing = false;
            data.failedObjectiveSpawns.clear();
            data.exploreTriggerId = 0;
            data.exploreTriggerSent = false;
            data.exploreTriggerAttempts = 0;
            data.exploreTriggerRetryAt = 0;
        }
    }
    if (data.pos == WorldPosition())
    {
        bool spawnResolved = false;
        bool unreachableSpawn = false;
        bool anyRemoteDestination = false;
        std::vector<QuestObjectivePosition> objectivePositions;
        bool const haveSpawnCandidates = GetQuestObjectivePositions(bot, questId, objectivePositions, false);

        auto skipSpawn = [&](QuestObjectivePosition const& candidate)
        { return candidate.spawnId && data.failedObjectiveSpawns.count({candidate.gameObject, candidate.spawnId}); };
        auto canTravel = [&](WorldPosition const& pos) { return CanTravelToDestination(pos); };
        auto applySpawn = [&](QuestObjectivePosition const* best, float bestDistance)
        {
            LOG_DEBUG("playerbots",
                      "[New RPG] {} quest {} destination source=spawn idx={} map{} ({:.1f}, {:.1f}, {:.1f}) "
                      "{:.0f} yd",
                      bot->GetName(), questId, best->objectiveIdx, best->pos.GetMapId(), best->pos.GetPositionX(),
                      best->pos.GetPositionY(), best->pos.GetPositionZ(), bestDistance);

            data.lastReachPOI = 0;
            data.routeFailSince = 0;
            data.objectiveRouteFailed = false;
            data.pos = best->pos;
            data.objectiveIdx = best->objectiveIdx;
            SetObjectiveSignature(data, sObjectMgr->GetQuestTemplate(questId));
            data.objectiveSpawnId = best->spawnId;
            data.objectiveIsGameObject = best->gameObject;
            data.objectiveSpawnMissing = false;
            data.exploreTriggerId = 0;
            data.exploreTriggerSent = false;
            data.exploreTriggerAttempts = 0;
            data.exploreTriggerRetryAt = 0;
            spawnResolved = true;
        };

        uint32 routeBudget = MAX_REMOTE_ROUTE_CHECKS;
        uint32& spawnCursor = RouteCursor(botAI, questId, QuestRouteScope::ObjectiveSpawn);
        uint32& poiCursor = RouteCursor(botAI, questId, QuestRouteScope::ObjectivePoi);
        QuestPositionChoice localSpawn;
        if (haveSpawnCandidates)
        {
            localSpawn = SelectQuestPosition(objectivePositions, botPos, skipSpawn, canTravel, false);
            if (localSpawn.best)
                applySpawn(localSpawn.best, localSpawn.distance);
        }

        bool foundPoi = false;
        POIInfo poi;
        if (!spawnResolved)
        {
            std::vector<POIInfo> localPois;
            std::vector<POIInfo> remotePois;
            std::vector<POIInfo> poiInfo;
            if (GetQuestPOIPosAndObjectiveIdx(questId, poiInfo))
            {
                for (POIInfo const& candidate : poiInfo)
                {
                    if (candidate.mapId == bot->GetMapId())
                        localPois.push_back(candidate);
                    else
                        remotePois.push_back(candidate);
                }
            }

            if (!localPois.empty())
            {
                poi = localPois[urand(0, localPois.size() - 1)];
                foundPoi = true;
            }
            else
            {
                anyRemoteDestination = (haveSpawnCandidates && localSpawn.hasRemoteCandidates) || !remotePois.empty();
                uint32 const poiReserve = !remotePois.empty() ? 2u : 0u;
                if (haveSpawnCandidates && localSpawn.hasRemoteCandidates)
                {
                    uint32 spawnBudget = routeBudget > poiReserve ? routeBudget - poiReserve : 0;
                    QuestPositionChoice const remoteSpawn = SelectQuestPosition(
                        objectivePositions, botPos, skipSpawn, canTravel, true, &spawnBudget, &spawnCursor);
                    if (remoteSpawn.unreachable)
                        unreachableSpawn = true;
                    routeBudget = spawnBudget + poiReserve;
                    if (remoteSpawn.best)
                        applySpawn(remoteSpawn.best, remoteSpawn.distance);
                }
                if (!spawnResolved && !remotePois.empty())
                {
                    if (std::optional<POIInfo> remotePoi =
                            SelectRemotePoi(remotePois, routeBudget, poiCursor, canTravel))
                    {
                        poi = *remotePoi;
                        foundPoi = true;
                    }
                }
            }
        }

        if (!spawnResolved && !foundPoi)
        {
            if (unreachableSpawn || data.objectiveRouteFailed || anyRemoteDestination)
                DeferQuestTravel(questId);
            // can't find a poi pos to go, stop doing quest for now
            botAI->rpgInfo.ChangeToIdle();
            return true;
        }

        if (!spawnResolved)
        {
            float dx = poi.pos.x, dy = poi.pos.y;
            float dz = poi.z;

            if (poi.hasBakedZ)
            {
                LOG_DEBUG("playerbots",
                          "[New RPG] {} quest {} destination source=baked map{} ({:.1f}, {:.1f}, {:.1f})",
                          bot->GetName(), questId, poi.mapId, dx, dy, dz);
            }
            else
            {
                LOG_DEBUG("playerbots",
                          "[New RPG] {} quest {} destination source=poi map{} ({:.1f}, {:.1f}, {:.1f})",
                          bot->GetName(), questId, poi.mapId, dx, dy, dz);
            }

            WorldPosition pos(poi.mapId, dx, dy, dz);
            data.lastReachPOI = 0;
            data.routeFailSince = 0;
            data.objectiveRouteFailed = false;
            data.pos = pos;
            data.objectiveIdx = poi.objectiveIdx;
            SetObjectiveSignature(data, sObjectMgr->GetQuestTemplate(questId));
            data.objectiveSpawnId = 0;
            data.objectiveIsGameObject = false;
            data.objectiveSpawnMissing = false;
            data.exploreTriggerId = poi.triggerId;
            data.exploreTriggerSent = false;
            data.exploreTriggerAttempts = 0;
            data.exploreTriggerRetryAt = 0;
        }
    }

    bool const exploreObjective = data.objectiveIdx == QUEST_OBJECTIVE_EXPLORE && data.exploreTriggerId != 0;
    AreaTrigger const* exploreTrigger = nullptr;
    bool exploreInside = false;
    if (exploreObjective)
    {
        // .reload areatrigger_involvedrelation can move or remove the relation; never send a
        // stale trigger.
        if (sObjectMgr->GetQuestForAreaTrigger(data.exploreTriggerId) != questId)
        {
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            data.exploreTriggerId = 0;
            data.exploreTriggerSent = false;
            data.lastReachPOI = 0;
            return true;
        }

        exploreTrigger = sObjectMgr->GetAreaTrigger(data.exploreTriggerId);

        // The trigger position/volume can change under the same ID; a saved destination outside
        // the live volume must be resolved again instead of walking the old route.
        if (!exploreTrigger || exploreTrigger->map != data.pos.GetMapId() ||
            !NewRpgHelpers::IsPositionInAreaTrigger(exploreTrigger, data.pos.GetPositionX(),
                                                     data.pos.GetPositionY(), data.pos.GetPositionZ()))
        {
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            data.exploreTriggerId = 0;
            data.exploreTriggerSent = false;
            data.exploreTriggerAttempts = 0;
            data.exploreTriggerRetryAt = 0;
            data.lastReachPOI = 0;
            return true;
        }

        exploreInside = bot->IsInAreaTriggerRadius(exploreTrigger);
    }

    // A trigger can be ignored by another script/player. Retry a bounded number of times instead
    // of starting the five-minute wait after the first attempt.
    if (exploreObjective && data.exploreTriggerSent && data.exploreTriggerAttempts < 3 &&
        GetMSTimeDiffToNow(data.exploreTriggerRetryAt) >= 10000)
    {
        data.exploreTriggerSent = false;
        data.lastReachPOI = 0;
    }

    // Area triggers are small; decide by the trigger volume, not a 10-yard distance. If the bot
    // is outside, keep approaching instead of starting the five-minute idle timer.
    bool const needApproach = exploreObjective
                                  ? (!exploreInside && !data.lastReachPOI)
                                  : (botPos.distance(data.pos) > DESTINATION_ARRIVAL_DISTANCE && !data.lastReachPOI);
    if (needApproach)
    {
        if (MoveFarTo(data.pos))
        {
            data.routeFailSince = 0;
            return true;
        }

        // RideTransport returns false while a ship is moving; that is normal travel, not a failed route.
        if (bot->GetTransport() || bot->IsBeingTeleported())
        {
            data.routeFailSince = 0;
            return true;
        }

        if (!data.routeFailSince)
            data.routeFailSince = getMSTime();
        else if (GetMSTimeDiffToNow(data.routeFailSince) >= ROUTE_FAIL_TIMEOUT_MS)
        {
            if (data.objectiveSpawnId)
            {
                data.failedObjectiveSpawns.insert({data.objectiveIsGameObject, data.objectiveSpawnId});
                data.objectiveRouteFailed = true;
                data.objectiveSpawnMissing = true;
                data.lastReachPOI = 0;
                data.pos = WorldPosition();
                data.objectiveIdx = 0;
                data.objectiveEntry = 0;
                data.objectiveCount = 0;
                data.objectiveSpawnId = 0;
                data.objectiveIsGameObject = false;
                data.exploreTriggerId = 0;
                data.exploreTriggerSent = false;
                data.exploreTriggerAttempts = 0;
                data.exploreTriggerRetryAt = 0;
                data.routeFailSince = 0;
                return true;
            }

            DeferQuestTravel(questId);
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            data.objectiveEntry = 0;
            data.objectiveCount = 0;
            data.objectiveSpawnId = 0;
            data.objectiveIsGameObject = false;
            data.exploreTriggerId = 0;
            data.exploreTriggerSent = false;
            data.exploreTriggerAttempts = 0;
            data.exploreTriggerRetryAt = 0;
            data.routeFailSince = 0;
            botAI->rpgInfo.ChangeToIdle();
            return true;
        }

        if (exploreObjective)
            return MoveRandomNear(1.0f);
        // Long-range sampler couldn't land a candidate: nudge the
        // bot a short distance so the next tick retries from a
        // different position instead of sitting idle.
        return MoveRandomNear(10.0f);
    }
    data.routeFailSince = 0;

    // Bots do not send CMSG_AREATRIGGER from movement, and the core only sets Explored in the
    // opcode handler. Send it once now that the destination (inside the trigger volume) is reached.
    if (exploreTrigger && exploreInside && !data.exploreTriggerSent)
    {
        WorldPacket packet(CMSG_AREATRIGGER);
        packet << data.exploreTriggerId;
        packet.rpos(0);
        bot->GetSession()->HandleAreaTriggerOpcode(packet);
        data.exploreTriggerSent = true;
        ++data.exploreTriggerAttempts;
        data.exploreTriggerRetryAt = getMSTime();
        return true;
    }

    if (!data.lastReachPOI && data.objectiveSpawnId && botPos.distance(data.pos) <= DESTINATION_ARRIVAL_DISTANCE &&
        !IsSpawnActive(bot, data.objectiveSpawnId, data.objectiveIsGameObject))
    {
        data.failedObjectiveSpawns.insert({data.objectiveIsGameObject, data.objectiveSpawnId});
        data.objectiveSpawnMissing = true;
        data.lastReachPOI = 0;
        data.pos = WorldPosition();
        data.objectiveIdx = 0;
        data.objectiveEntry = 0;
        data.objectiveCount = 0;
        data.objectiveSpawnId = 0;
        data.objectiveIsGameObject = false;
        return true;
    }

    // Now we are near the quest objective
    // kill mobs and looting quest should be done automatically by grind strategy

    if (!data.lastReachPOI)
    {
        data.lastReachPOI = getMSTime();
        return true;
    }
    // stayed at this POI for more than 5 minutes
    if (GetMSTimeDiffToNow(data.lastReachPOI) >= poiStayTime)
    {
        if (data.objectiveSpawnMissing)
        {
            // The previous target was unavailable, not a failed objective attempt; retry once
            // before treating the POI visit as no-progress.
            data.objectiveSpawnMissing = false;
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            data.objectiveEntry = 0;
            data.objectiveCount = 0;
            data.objectiveSpawnId = 0;
            data.objectiveIsGameObject = false;
            return true;
        }

        // A pool/event roll can move the objective spawn while the bot is travelling; re-resolve
        // instead of recording NoProgress at a spawn that can no longer appear.
        if (data.objectiveSpawnId && !IsSpawnActive(bot, data.objectiveSpawnId, data.objectiveIsGameObject))
        {
            data.failedObjectiveSpawns.insert({data.objectiveIsGameObject, data.objectiveSpawnId});
            data.objectiveSpawnMissing = true;
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            data.objectiveEntry = 0;
            data.objectiveCount = 0;
            data.objectiveSpawnId = 0;
            data.objectiveIsGameObject = false;
            return true;
        }

        if (data.objectiveSpawnId)
        {
            QuestObjectivePosition current{data.objectiveIdx, data.pos, data.objectiveSpawnId,
                                           data.objectiveIsGameObject};
            WorldObject* ender = FindLoadedSpawn(bot, current);
            if (!ender || (data.objectiveIsGameObject && !ender->ToGameObject()->isSpawned()))
            {
                // Event/script despawn: exclude this spawn and re-resolve instead of NoProgress.
                data.failedObjectiveSpawns.insert({data.objectiveIsGameObject, data.objectiveSpawnId});
                data.objectiveSpawnMissing = true;
                data.lastReachPOI = 0;
                data.pos = WorldPosition();
                data.objectiveIdx = 0;
                data.objectiveEntry = 0;
                data.objectiveCount = 0;
                data.objectiveSpawnId = 0;
                data.objectiveIsGameObject = false;
                return true;
            }
        }

        bool hasProgression = false;
        int32 currentObjective = data.objectiveIdx;
        // check if the objective has progression
        Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
        if (!quest)
        {
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            botAI->rpgInfo.ChangeToIdle();
            return false;
        }

        QuestStatusData const& q_status = bot->getQuestStatusMap().at(questId);
        if (currentObjective == QUEST_OBJECTIVE_EXPLORE)
        {
            // The area trigger changes the quest status; there is no kill/item count to inspect.
            hasProgression = true;
        }
        else if (currentObjective >= 0 && currentObjective < QUEST_OBJECTIVES_COUNT)
        {
            if (q_status.CreatureOrGOCount[currentObjective] != 0 && quest->RequiredNpcOrGoCount[currentObjective])
                hasProgression = true;
        }
        else if (currentObjective >= QUEST_OBJECTIVES_COUNT &&
                 currentObjective < QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT)
        {
            if (q_status.ItemCount[currentObjective - QUEST_OBJECTIVES_COUNT] != 0 &&
                quest->RequiredItemCount[currentObjective - QUEST_OBJECTIVES_COUNT])
                hasProgression = true;
        }
        else if (currentObjective >= QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT &&
                 currentObjective < QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT + QUEST_SOURCE_ITEM_IDS_COUNT)
        {
            int32 const idx = currentObjective - QUEST_OBJECTIVES_COUNT - QUEST_ITEM_OBJECTIVES_COUNT;
            uint32 const itemId = quest->ItemDrop[idx];
            if (itemId && bot->GetItemCount(itemId, false) != 0)
                hasProgression = true;
        }
        if (!hasProgression)
        {
            // we has reach the poi for more than 5 mins but no progession
            // may not be able to complete this quest, marked as abandoned
            /// @TODO: It may be better to make lowPriorityQuest a global set shared by all bots (or saved in db)
            botAI->lowPriorityQuest.insert(questId);
            botAI->RecordQuestAbandoned(questId, QuestAbandonReason::NoProgress);
            LOG_DEBUG("playerbots", "[New RPG] {} marked as abandoned quest {}", bot->GetName(), questId);
            botAI->rpgInfo.ChangeToIdle();
            return true;
        }
        // clear and select another poi later
        data.lastReachPOI = 0;
        data.pos = WorldPosition();
        data.objectiveIdx = 0;
        return true;
    }

    // At the POI: keep the bot actively placed but avoid large
    // random 20yd hops that look like pacing back and forth. A small
    // ~8yd wander reads as the bot looking around while grind/loot
    // strategies do their work.
    return MoveRandomNear(8.0f);
}

bool NewRpgDoQuestAction::SelectSpawnTurnInDestination(NewRpgInfo::DoQuest& data, uint32 questId,
                                                       std::vector<QuestObjectivePosition> const& enderPositions,
                                                       bool remotePass, uint32& routeBudget, uint32& routeCursor,
                                                       bool& hasRemoteCandidates)
{
    WorldPosition botPos(bot);
    QuestPositionChoice const choice = SelectQuestPosition(
        enderPositions, botPos,
        [&](QuestObjectivePosition const& candidate)
        {
            if (candidate.spawnId && data.failedEnderSpawns.count({candidate.gameObject, candidate.spawnId}))
                return true;

            // Reject only an ender that is already loaded and fails the interaction check. An
            // unloaded spawn stays eligible; it is re-checked again when the bot reaches it.
            if (WorldObject* ender = FindLoadedSpawn(bot, candidate))
                if (!NewRpgHelpers::IsQuestEnder(ender, questId) ||
                    !NewRpgHelpers::CanInteractWithQuestGiver(bot, ender))
                    return true;

            return false;
        },
        [&](WorldPosition const& pos) { return CanTravelToDestination(pos); }, remotePass, &routeBudget, &routeCursor);
    hasRemoteCandidates = choice.hasRemoteCandidates;
    if (choice.unreachable)
        data.enderUnreachable = true;

    QuestObjectivePosition const* best = choice.best;
    if (!best)
        return false;

    LOG_DEBUG("playerbots", "[New RPG] {} quest {} turn-in source=spawn map{} ({:.1f}, {:.1f}, {:.1f}) {:.0f} yd",
              bot->GetName(), questId, best->pos.GetMapId(), best->pos.GetPositionX(), best->pos.GetPositionY(),
              best->pos.GetPositionZ(), choice.distance);

    data.lastReachPOI = 0;
    data.routeFailSince = 0;
    data.enderRouteFailed = false;
    data.pos = best->pos;
    data.objectiveIdx = -1;
    data.enderSpawnId = best->spawnId;
    data.enderIsGameObject = best->gameObject;
    data.enderMissing = false;
    data.enderUnreachable = false;
    return true;
}

bool NewRpgDoQuestAction::DoCompletedQuest(NewRpgInfo::DoQuest& data)
{
    uint32 questId = data.questId;
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    if (!quest)
    {
        botAI->rpgInfo.ChangeToIdle();
        return true;
    }

    WorldPosition botPos(bot);

    if (data.objectiveIdx != -1)
    {
        // if quest is completed, back to poi with -1 idx to reward
        if (!data.completionAnnounced)
        {
            BroadcastHelper::BroadcastQuestUpdateComplete(botAI, bot, quest);
            botAI->RecordQuestCompleted(questId);
            data.completionAnnounced = true;
        }

        uint32 routeBudget = MAX_REMOTE_ROUTE_CHECKS;
        uint32& enderCursor = RouteCursor(botAI, questId, QuestRouteScope::EnderSpawn);
        uint32& poiCursor = RouteCursor(botAI, questId, QuestRouteScope::EnderPoi);
        std::vector<QuestObjectivePosition> enderPositions;
        bool const haveEnderCandidates = GetQuestObjectivePositions(bot, questId, enderPositions, true);
        bool hasRemoteEnder = false;
        data.enderUnreachable = false;
        bool enderResolved = false;
        if (haveEnderCandidates)
        {
            enderResolved = SelectSpawnTurnInDestination(data, questId, enderPositions, false, routeBudget, enderCursor,
                                                         hasRemoteEnder);
        }

        bool foundPoi = false;
        POIInfo poi;
        bool anyRemoteDestination = hasRemoteEnder;
        if (!enderResolved)
        {
            std::vector<POIInfo> localPois;
            std::vector<POIInfo> remotePois;
            std::vector<POIInfo> poiInfo;
            if (GetQuestPOIPosAndObjectiveIdx(questId, poiInfo, true))
            {
                for (POIInfo const& candidate : poiInfo)
                {
                    if (candidate.mapId == bot->GetMapId())
                        localPois.push_back(candidate);
                    else
                        remotePois.push_back(candidate);
                }
            }

            if (!localPois.empty())
            {
                poi = localPois.front();
                foundPoi = true;
            }
            else
            {
                anyRemoteDestination = anyRemoteDestination || !remotePois.empty();
                uint32 const poiReserve = !remotePois.empty() ? 2u : 0u;
                if (haveEnderCandidates && hasRemoteEnder)
                {
                    uint32 spawnBudget = routeBudget > poiReserve ? routeBudget - poiReserve : 0;
                    bool ignoredRemote = false;
                    enderResolved = SelectSpawnTurnInDestination(data, questId, enderPositions, true, spawnBudget,
                                                                 enderCursor, ignoredRemote);
                    routeBudget = spawnBudget + poiReserve;
                }
                if (!enderResolved && !remotePois.empty())
                {
                    if (std::optional<POIInfo> remotePoi =
                            SelectRemotePoi(remotePois, routeBudget, poiCursor,
                                            [&](WorldPosition const& pos) { return CanTravelToDestination(pos); }))
                    {
                        poi = *remotePoi;
                        foundPoi = true;
                    }
                }
            }
        }

        if (!enderResolved && !foundPoi)
        {
            // No usable spawn ender or reward POI remains. A retryable route/selection failure
            // defers the quest; only a genuinely missing ender is made permanent.
            if (data.enderUnreachable || data.enderRouteFailed || anyRemoteDestination)
                DeferQuestTravel(questId);
            else if (data.enderMissing)
            {
                botAI->lowPriorityQuest.insert(questId);
                botAI->RecordQuestAbandoned(questId, QuestAbandonReason::CannotTurnIn);
            }
            botAI->rpgInfo.ChangeToIdle();
            return false;
        }

        if (!enderResolved)
        {
            // now we get the place to get rewarded
            float dx = poi.pos.x, dy = poi.pos.y, dz = poi.z;

            if (poi.hasBakedZ)
            {
                LOG_DEBUG("playerbots",
                          "[New RPG] {} quest {} turn-in source=baked map{} ({:.1f}, {:.1f}, {:.1f})",
                          bot->GetName(), questId, poi.mapId, dx, dy, dz);
            }
            else
            {
                LOG_DEBUG("playerbots",
                          "[New RPG] {} quest {} turn-in source=poi map{} ({:.1f}, {:.1f}, {:.1f})",
                          bot->GetName(), questId, poi.mapId, dx, dy, dz);
            }

            data.lastReachPOI = 0;
            data.routeFailSince = 0;
            data.enderRouteFailed = false;
            data.pos = WorldPosition(poi.mapId, dx, dy, dz);
            data.objectiveIdx = -1;
            data.enderSpawnId = 0;
            data.enderMissing = false;
            data.enderUnreachable = false;
        }
    }

    if (data.pos == WorldPosition())
        return false;

    // A spawn that only loaded while approaching can still fail the interaction check. Drop it
    // and reselect the next nearest ender instead of waiting out the full turn-in timeout.
    if (data.objectiveIdx == -1 && data.enderSpawnId && botPos.distance(data.pos) <= DESTINATION_ARRIVAL_DISTANCE)
    {
        QuestObjectivePosition current{-1, data.pos, data.enderSpawnId, data.enderIsGameObject};
        WorldObject* ender = FindLoadedSpawn(bot, current);
        if (!ender)
        {
            // The spawn is absent (script/event state), not merely outside the grid. Exclude this
            // ender and let the next tick try another one; only give up when none remains.
            LOG_DEBUG("playerbots", "[New RPG] {} quest {} turn-in ender spawn {} is not loaded",
                      bot->GetName(), questId, data.enderSpawnId);
            data.failedEnderSpawns.insert({data.enderIsGameObject, data.enderSpawnId});
            data.enderMissing = true;
            data.enderSpawnId = 0;
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            return true;
        }

        if (!NewRpgHelpers::IsQuestEnder(ender, questId) ||
            !NewRpgHelpers::CanInteractWithQuestGiver(bot, ender))
        {
            LOG_DEBUG("playerbots", "[New RPG] {} quest {} turn-in ender spawn {} is not a valid ender",
                      bot->GetName(), questId, data.enderSpawnId);
            data.failedEnderSpawns.insert({data.enderIsGameObject, data.enderSpawnId});
            data.enderMissing = false;
            data.enderSpawnId = 0;
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;  // reselect a turn-in destination on the next tick
            return true;
        }
    }

    if (botPos.distance(data.pos) > DESTINATION_ARRIVAL_DISTANCE && !data.lastReachPOI)
    {
        if (MoveFarTo(data.pos))
        {
            data.routeFailSince = 0;
            return true;
        }

        // RideTransport returns false while a ship is moving; that is normal travel, not a failed route.
        if (bot->GetTransport() || bot->IsBeingTeleported())
        {
            data.routeFailSince = 0;
            return true;
        }

        if (!data.routeFailSince)
            data.routeFailSince = getMSTime();
        else if (GetMSTimeDiffToNow(data.routeFailSince) >= ROUTE_FAIL_TIMEOUT_MS)
        {
            if (data.enderSpawnId)
            {
                data.failedEnderSpawns.insert({data.enderIsGameObject, data.enderSpawnId});
                data.enderRouteFailed = true;
                data.lastReachPOI = 0;
                data.pos = WorldPosition();
                data.objectiveIdx = 0;
                data.enderSpawnId = 0;
                data.enderIsGameObject = false;
                data.enderMissing = false;
                data.enderUnreachable = false;
                data.routeFailSince = 0;
                return true;
            }

            DeferQuestTravel(questId);
            data.lastReachPOI = 0;
            data.pos = WorldPosition();
            data.objectiveIdx = 0;
            data.enderSpawnId = 0;
            data.enderIsGameObject = false;
            data.enderMissing = false;
            data.enderUnreachable = false;
            data.routeFailSince = 0;
            botAI->rpgInfo.ChangeToIdle();
            return true;
        }
        return MoveRandomNear(10.0f);
    }
    data.routeFailSince = 0;

    // Now we are near the qoi of reward
    // the quest should be rewarded by SearchQuestGiverAndAcceptOrReward
    if (!data.lastReachPOI)
    {
        data.lastReachPOI = getMSTime();
        return true;
    }
    // stayed at this POI for more than 5 minutes
    if (GetMSTimeDiffToNow(data.lastReachPOI) >= poiStayTime)
    {
        // e.g. Can not reward quest to gameobjects
        /// @TODO: It may be better to make lowPriorityQuest a global set shared by all bots (or saved in db)
        botAI->lowPriorityQuest.insert(questId);
        botAI->RecordQuestAbandoned(questId, QuestAbandonReason::CannotTurnIn);
        LOG_DEBUG("playerbots", "[New RPG] {} marked as abandoned quest {}", bot->GetName(), questId);
        botAI->rpgInfo.ChangeToIdle();
        return true;
    }
    return false;
}

bool NewRpgTravelFlightAction::Execute(Event /*event*/)
{
    NewRpgInfo& info = botAI->rpgInfo;
    auto* dataPtr = std::get_if<NewRpgInfo::TravelFlight>(&info.data);
    if (!dataPtr)
        return false;

    auto& data = *dataPtr;
    if (!bot->IsInFlight() && SearchQuestGiverAndAcceptOrReward())
        return true;

    if (bot->IsInFlight())
    {
        data.inFlight = true;
        ContinueCrossMapTaxi();
        return false;
    }

    // after landing, stop here and let the status update switch to idle
    if (data.inFlight)
        return false;

    if (bot->GetDistance(data.flightMasterPos) > INTERACTION_DISTANCE)
        return MoveFarTo(data.flightMasterPos);

    Creature* flightMaster = bot->FindNearestCreature(data.flightMasterEntry, INTERACTION_DISTANCE * 3);
    if (!flightMaster || !flightMaster->IsAlive())
    {
        info.ChangeToIdle();
        return true;
    }
    if (bot->GetDistance(flightMaster) > INTERACTION_DISTANCE)
        return MoveFarTo(flightMaster);

    std::vector<uint32> nodes = data.path;

    botAI->RemoveShapeshift();
    if (bot->IsMounted())
        bot->Dismount();

    bot->GetSession()->SendLearnNewTaxiNode(flightMaster);

    if (!bot->ActivateTaxiPathTo(nodes, flightMaster, 0))
    {
        LOG_DEBUG("playerbots", "[New RPG] {} active taxi path {} (from {} to {}) failed", bot->GetName(),
                  flightMaster->GetEntry(), nodes.empty() ? 0 : nodes.front(), nodes.empty() ? 0 : nodes.back());
        info.ChangeToIdle();
        return true;
    }
    return true;
}

void NewRpgTravelFlightAction::ContinueCrossMapTaxi()
{
    if (bot->IsBeingTeleported())
        return;

    if (!bot->movespline->Finalized())
        return;

    MotionMaster* mm = bot->GetMotionMaster();
    if (!mm || mm->GetCurrentMovementGeneratorType() != FLIGHT_MOTION_TYPE)
        return;

    // Check if we are at our destination.
    uint32 nextDest = bot->m_taxi.GetTaxiDestination();
    if (!nextDest)
        return;

    // Confirm next node needs different map.
    TaxiNodesEntry const* nextNode = sTaxiNodesStore.LookupEntry(nextDest);
    if (!nextNode || nextNode->map_id == bot->GetMapId())
        return;

    FlightPathMovementGenerator* flight = dynamic_cast<FlightPathMovementGenerator*>(mm->top());
    if (!flight)
        return;

    LOG_DEBUG("playerbots", "[New RPG] {} continuing taxi across map boundary (next node {} on map {})",
              bot->GetName(), nextDest, nextNode->map_id);

    flight->SetCurrentNodeAfterTeleport();

    if (flight->HasArrived())
        return;

    TaxiPathNodeEntry const* node = flight->GetPath()[flight->GetCurrentNode()];
    flight->SkipCurrentNode();

    bot->TeleportTo(nextNode->map_id, node->x, node->y, node->z, bot->GetOrientation(), TELE_TO_NOT_LEAVE_TAXI);
}
