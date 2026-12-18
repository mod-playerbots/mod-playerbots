/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NewRpgDoQuest.h"

#include <algorithm>
#include <cfloat>
#include <unordered_map>

#include "BroadcastHelper.h"
#include "CellImpl.h"
#include "ChatHelper.h"
#include "Creature.h"
#include "G3D/Vector2.h"
#include "GameObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Item.h"
#include "LastMovementValue.h"
#include "LootMgr.h"
#include "LootObjectStack.h"
#include "NearestGameObjects.h"
#include "NewRpgInfo.h"
#include "ObjectMgr.h"
#include "Opcodes.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "QuestDef.h"
#include "Random.h"
#include "SharedDefines.h"
#include "SpellAuraDefines.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "TravelMgr.h"
#include "WorldPacket.h"
#include "WorldSession.h"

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
        botAI->rpgInfo.ChangeToDoQuest(questId, quest, true);
        bot->Whisper("Start to do quest " + std::to_string(questId), LANG_UNIVERSAL, owner);
        return true;
    }
    bot->Whisper("Invalid quest " + text, LANG_UNIVERSAL, owner);
    return false;
}

Unit* NewRpgAttackQuestTargetAction::GetTarget()
{
    auto* data = std::get_if<NewRpgInfo::DoQuest>(&botAI->rpgInfo.data);
    if (!data || !data->targetGuid.IsAnyTypeCreature())
        return nullptr;

    return botAI->GetUnit(data->targetGuid);
}

bool NewRpgAttackQuestTargetAction::Execute(Event /*event*/)
{
    verbose = false;

    Unit* target = GetTarget();
    if (!target || !target->IsInWorld() || !target->IsAlive())
        return false;

    if (bot->IsFriendlyTo(target) || !bot->IsValidAttackTarget(target))
        return false;

    bot->SetSelection(target->GetGUID());
    context->GetValue<Unit*>("current target")->Set(target);

    // Stop the move before the attack. The active spline ends at the position of the mob.
    LastMovement& lastMovement = AI_VALUE(LastMovement&, "last movement");
    bool moveControlled = bot->GetMotionMaster()->GetMotionSlotType(MOTION_SLOT_CONTROLLED) != NULL_MOTION_TYPE;
    if (bot->isMoving() && lastMovement.priority < MovementPriority::MOVEMENT_COMBAT && !moveControlled)
    {
        lastMovement.clear();
        bot->GetMotionMaster()->Clear(false);
        bot->StopMoving();
    }

    if (bot->IsMounted())
    {
        bot->Dismount();
        return true;
    }

    bool result = Attack(target);
    LOG_DEBUG("playerbots", "[New RPG] {} attack quest target {} ({}): {}", bot->GetName(), target->GetName(),
              target->GetGUID().ToString(), result ? "engaged" : "refused");
    return result;
}

bool NewRpgDoQuestAction::isUseful()
{
    if (!bot->isMoving() || bot->IsInFlight())
        return true;

    return !lastExecuteMs || GetMSTimeDiffToNow(lastExecuteMs) >= scanInterval;
}

bool NewRpgDoQuestAction::Execute(Event /*event*/)
{
    lastExecuteMs = getMSTime();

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

QuestStatusData const* NewRpgDoQuestAction::GetQuestStatus(uint32 questId) const
{
    auto const& statusMap = bot->getQuestStatusMap();
    auto it = statusMap.find(questId);
    return it == statusMap.end() ? nullptr : &it->second;
}

bool NewRpgDoQuestAction::IsObjectiveCompleted(NewRpgInfo::DoQuest const& data) const
{
    // The index is -1 for the turn-in. If the quest becomes incomplete again, the bot selects a new objective.
    if (data.objectiveIdx < 0)
        return true;

    Quest const* quest = sObjectMgr->GetQuestTemplate(data.questId);
    QuestStatusData const* q_status = GetQuestStatus(data.questId);
    if (!quest || !q_status)
        return true;

    int32 idx = data.objectiveIdx;
    if (idx < QUEST_OBJECTIVES_COUNT)
        return q_status->CreatureOrGOCount[idx] >= quest->RequiredNpcOrGoCount[idx];

    if (idx < QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT)
        return q_status->ItemCount[idx - QUEST_OBJECTIVES_COUNT] >=
               quest->RequiredItemCount[idx - QUEST_OBJECTIVES_COUNT];

    return true;
}

bool NewRpgDoQuestAction::HasObjectiveProgress(NewRpgInfo::DoQuest const& data) const
{
    if (data.objectiveIdx < 0)
        return false;

    Quest const* quest = sObjectMgr->GetQuestTemplate(data.questId);
    QuestStatusData const* q_status = GetQuestStatus(data.questId);
    if (!quest || !q_status)
        return false;

    int32 idx = data.objectiveIdx;
    if (idx < QUEST_OBJECTIVES_COUNT)
        return q_status->CreatureOrGOCount[idx] != 0 && quest->RequiredNpcOrGoCount[idx];

    if (idx < QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT)
        return q_status->ItemCount[idx - QUEST_OBJECTIVES_COUNT] != 0 &&
               quest->RequiredItemCount[idx - QUEST_OBJECTIVES_COUNT];

    return false;
}

void NewRpgDoQuestAction::ClearTarget(NewRpgInfo::DoQuest& data)
{
    if (data.targetGuid.IsGameObject())
    {
        LootObject lootTarget = AI_VALUE(LootObject, "loot target");
        if (lootTarget.guid == data.targetGuid)
            context->GetValue<LootObject>("loot target")->Set(LootObject());
    }
    data.targetGuid = ObjectGuid::Empty;
    data.targetPos = WorldPosition();
    data.targetSince = 0;
    data.lastEngage = 0;
}

void NewRpgDoQuestAction::ResetObjectiveSpawn(NewRpgInfo::DoQuest& data)
{
    data.spawnGuid = 0;
    data.pos = WorldPosition();
    data.objectiveIdx = 0;
    data.lastReachPOI = 0;
    data.spawnSince = 0;
    data.travelTime = 0;
    data.lastScan = 0;
    data.poiFallback = false;
    ClearTarget(data);
}

void NewRpgDoQuestAction::AllowTravelTime(NewRpgInfo::DoQuest& data)
{
    float const seconds = bot->GetDistance(data.pos) * travelDetourFactor / playerBaseMoveSpeed[MOVE_RUN];
    data.travelTime = uint32(seconds * IN_MILLISECONDS);
    data.longestTravelTime = std::max(data.longestTravelTime, data.travelTime);
}

bool NewRpgDoQuestAction::SelectObjectiveSpawn(NewRpgInfo::DoQuest& data)
{
    QuestSpawnChoice const choice =
        sTravelMgr.SelectQuestObjectiveSpawn(bot, data.questId, data.triedSpawns, data.ordered);
    if (!choice.spawn)
    {
        if (data.triedSpawns.empty())
            return false;

        data.triedSpawns.clear();
        return true;
    }

    data.spawnGuid = choice.spawn->GetRawValue();
    data.objectiveIdx = choice.objectiveIdx;
    data.pos = *choice.spawn;
    data.lastReachPOI = 0;
    data.spawnSince = getMSTime();
    AllowTravelTime(data);
    data.lastScan = 0;
    return true;
}

bool NewRpgDoQuestAction::SelectObjectivePoi(NewRpgInfo::DoQuest& data)
{
    std::vector<POIInfo> poiInfo;
    if (!GetQuestPOIPosAndObjectiveIdx(data.questId, poiInfo))
        return false;

    POIInfo const& poi = poiInfo[urand(0, poiInfo.size() - 1)];
    data.spawnGuid = 0;
    data.objectiveIdx = poi.objectiveIdx;
    data.pos = WorldPosition(bot->GetMapId(), poi.pos.x, poi.pos.y, poi.z);
    data.poiFallback = true;
    data.lastReachPOI = 0;
    data.spawnSince = getMSTime();
    AllowTravelTime(data);
    data.lastScan = 0;
    return true;
}

// A quest POI has no height, so the bot goes to the spawn point of the quest ender.
bool NewRpgDoQuestAction::SelectQuestEnder(NewRpgInfo::DoQuest& data)
{
    GuidPosition const* spawn = sTravelMgr.SelectQuestEnderSpawn(bot, data.questId, data.triedSpawns, data.ordered);
    if (!spawn)
        return false;

    data.spawnGuid = spawn->GetRawValue();
    data.pos = *spawn;
    return true;
}

bool NewRpgDoQuestAction::IsIncompleteObjectiveEntry(NewRpgInfo::DoQuest const& data, uint32 entry) const
{
    QuestStatusData const* q_status = GetQuestStatus(data.questId);
    if (!data.quest || !q_status)
        return false;

    for (int32 idx = 0; idx < QUEST_OBJECTIVES_COUNT; ++idx)
        if (data.quest->RequiredNpcOrGo[idx] == int32(entry) &&
            q_status->CreatureOrGOCount[idx] < data.quest->RequiredNpcOrGoCount[idx])
            return true;

    return false;
}

bool NewRpgDoQuestAction::IsWrittenOff(NewRpgInfo::DoQuest const& data, ObjectGuid guid) const
{
    auto it = data.visited.find(guid);
    return it != data.visited.end() && GetMSTimeDiffToNow(it->second) < writeOffTime;
}

bool NewRpgDoQuestAction::IsValidCreatureTarget(NewRpgInfo::DoQuest const& data, Creature* creature) const
{
    if (!creature || !creature->IsInWorld() || !creature->IsAlive())
        return false;

    if (IsWrittenOff(data, creature->GetGUID()))
        return false;

    if (creature->hasLootRecipient() && !creature->isTappedBy(bot))
        return false;

    return true;
}

bool NewRpgDoQuestAction::IsValidGoTarget(NewRpgInfo::DoQuest const& data, GameObject* go) const
{
    if (!go || !go->IsInWorld() || !go->isSpawned())
        return false;

    if (go->GetGoState() != GO_STATE_READY)
        return false;

    if (IsWrittenOff(data, go->GetGUID()))
        return false;

    return true;
}

bool NewRpgDoQuestAction::HasNeededQuestItem(GameObject* go) const
{
    GameObjectQuestItemList const* items = sObjectMgr->GetGameObjectQuestItemList(go->GetEntry());
    if (!items)
        return false;

    for (uint32 itemId : *items)
        if (LootObject::IsNeededForQuest(bot, itemId))
            return true;

    return false;
}

// The hold has a time limit, because nothing clears "loot target" after the corpse despawns.
bool NewRpgDoQuestAction::HoldForLoot(NewRpgInfo::DoQuest& data)
{
    if (AI_VALUE(LootObject, "loot target").IsEmpty())
    {
        data.lootHoldSince = 0;
        return false;
    }

    if (!data.lootHoldSince)
        data.lootHoldSince = getMSTime();

    return GetMSTimeDiffToNow(data.lootHoldSince) < lootHoldTime;
}

void NewRpgDoQuestAction::WriteOffTarget(NewRpgInfo::DoQuest& data)
{
    if (data.targetGuid)
        data.visited[data.targetGuid] = getMSTime();
    ClearTarget(data);
}

WorldObject* NewRpgDoQuestAction::ScanEntryObjectives(NewRpgInfo::DoQuest const& data, float scanRange) const
{
    QuestStatusData const* q_status = GetQuestStatus(data.questId);
    if (!q_status)
        return nullptr;

    WorldObject* nearest = nullptr;
    float nearestDist = scanRange;
    auto keepNearest = [&](WorldObject* obj)
    {
        float const dist = bot->GetDistance(obj);
        if (dist < nearestDist)
        {
            nearestDist = dist;
            nearest = obj;
        }
    };

    std::vector<uint32> creatureEntries;
    std::vector<uint32> goEntries;
    for (int32 idx = 0; idx < QUEST_OBJECTIVES_COUNT; ++idx)
    {
        int32 const entry = data.quest->RequiredNpcOrGo[idx];
        if (!entry || q_status->CreatureOrGOCount[idx] >= data.quest->RequiredNpcOrGoCount[idx])
            continue;

        if (entry > 0)
        {
            // A credit marker has no spawn, so add the creatures that give its kill credit.
            creatureEntries.push_back(uint32(entry));
            std::vector<uint32> const& sources = sTravelMgr.GetQuestKillSources(data.questId, uint32(idx));
            creatureEntries.insert(creatureEntries.end(), sources.begin(), sources.end());
        }
        else
        {
            goEntries.push_back(static_cast<uint32>(-entry));
        }
    }

    if (!creatureEntries.empty())
    {
        std::list<Creature*> creatures;
        bot->GetCreatureListWithEntryInGrid(creatures, creatureEntries, scanRange);
        for (Creature* creature : creatures)
            if (IsValidCreatureTarget(data, creature))
                keepNearest(creature);
    }

    if (!goEntries.empty())
    {
        std::list<GameObject*> gos;
        bot->GetGameObjectListWithEntryInGrid(gos, goEntries, scanRange);
        for (GameObject* go : gos)
            if (IsValidGoTarget(data, go))
                keepNearest(go);
    }

    return nearest;
}

WorldObject* NewRpgDoQuestAction::ScanItemObjective(NewRpgInfo::DoQuest const& data, float scanRange) const
{
    std::vector<int32> const* craftSources = nullptr;
    if (!sTravelMgr.GetQuestCraftReagents(data.questId, uint32(data.objectiveIdx) - QUEST_OBJECTIVES_COUNT).empty())
        craftSources = &sTravelMgr.GetQuestObjectiveEntries(data.questId, 1u << data.objectiveIdx);

    WorldObject* nearest = nullptr;
    float nearestDist = scanRange;
    auto keepNearest = [&](WorldObject* obj)
    {
        float const dist = bot->GetDistance(obj);
        if (dist < nearestDist)
        {
            nearestDist = dist;
            nearest = obj;
        }
    };

    std::unordered_set<uint32> const& transformSources = sTravelMgr.GetQuestTransformSources(data.questId);
    std::unordered_map<uint32, bool> questLoot;
    std::list<Unit*> units;
    Acore::AnyUnitInObjectRangeCheck check(bot, scanRange);
    Acore::UnitListSearcher<Acore::AnyUnitInObjectRangeCheck> searcher(bot, units, check);
    Cell::VisitObjects(bot, searcher, scanRange);
    for (Unit* unit : units)
    {
        Creature* creature = unit->ToCreature();
        if (!creature || !IsValidCreatureTarget(data, creature))
            continue;

        uint32 lootId = creature->GetCreatureTemplate()->lootid;
        bool const dropsReagent = craftSources && std::find(craftSources->begin(), craftSources->end(),
                                                            int32(creature->GetEntry())) != craftSources->end();
        bool dropsWanted = false;
        if (!dropsReagent && lootId)
        {
            auto cached = questLoot.find(lootId);
            if (cached == questLoot.end())
                cached = questLoot.emplace(lootId, LootTemplates_Creature.HaveQuestLootForPlayer(lootId, bot)).first;

            dropsWanted = cached->second;
        }

        if (!dropsReagent && !dropsWanted && !transformSources.count(creature->GetEntry()))
            continue;

        keepNearest(creature);
    }

    std::list<GameObject*> gos;
    AnyGameObjectInObjectRangeCheck goCheck(bot, scanRange);
    Acore::GameObjectListSearcher<AnyGameObjectInObjectRangeCheck> goSearcher(bot, gos, goCheck);
    Cell::VisitObjects(bot, goSearcher, scanRange);
    for (GameObject* go : gos)
        if (IsValidGoTarget(data, go) && HasNeededQuestItem(go))
            keepNearest(go);

    return nearest;
}

bool NewRpgDoQuestAction::ScanForObjectiveTarget(NewRpgInfo::DoQuest& data, float maxDist)
{
    if (!data.quest)
        return false;

    float const scanRange = std::min({maxDist, objectiveScanRange, sPlayerbotAIConfig.SightDistance});
    WorldObject* target = data.objectiveIdx < QUEST_OBJECTIVES_COUNT ? ScanEntryObjectives(data, scanRange)
                                                                     : ScanItemObjective(data, scanRange);
    if (!target)
        return false;

    data.targetGuid = target->GetGUID();
    data.targetPos =
        WorldPosition(bot->GetMapId(), target->GetPositionX(), target->GetPositionY(), target->GetPositionZ());
    data.targetSince = 0;
    LOG_DEBUG("playerbots", "[New RPG] {} found quest target {} (dist {}) for quest {} objective {}", bot->GetName(),
              data.targetGuid.ToString(), bot->GetDistance(target), data.questId, data.objectiveIdx);
    return true;
}

bool NewRpgDoQuestAction::EngageTarget(NewRpgInfo::DoQuest& data)
{
    if (bot->IsInCombat())
    {
        data.targetSince = getMSTime();
        return false;
    }

    if (data.lastEngage && GetMSTimeDiffToNow(data.lastEngage) > 5000)
        data.targetSince = getMSTime();
    data.lastEngage = getMSTime();

    if (data.targetGuid.IsAnyTypeCreature())
    {
        Unit* unit = botAI->GetUnit(data.targetGuid);
        Creature* creature = unit ? unit->ToCreature() : nullptr;
        if (!creature || !creature->IsAlive())
        {
            if (creature)
                AI_VALUE(LootObjectStack*, "available loot")->Add(data.targetGuid);
            ClearTarget(data);
            return true;
        }

        if (creature->hasLootRecipient() && !creature->isTappedBy(bot))
        {
            WriteOffTarget(data);
            return true;
        }

        if (!data.targetSince)
            data.targetSince = getMSTime();
        else if (GetMSTimeDiffToNow(data.targetSince) >= targetEngageTimeout)
        {
            LOG_DEBUG("playerbots", "[New RPG] {} wrote off quest target {} for quest {}", bot->GetName(),
                      data.targetGuid.ToString(), data.questId);
            WriteOffTarget(data);
            return true;
        }

        return EngageCreature(data, creature);
    }

    if (data.targetGuid.IsGameObject())
    {
        GameObject* go = botAI->GetGameObject(data.targetGuid);
        if (!go || !go->isSpawned())
        {
            ClearTarget(data);
            return true;
        }

        if (!data.targetSince)
            data.targetSince = getMSTime();
        else if (GetMSTimeDiffToNow(data.targetSince) >= targetEngageTimeout)
        {
            LOG_DEBUG("playerbots", "[New RPG] {} wrote off quest target {} for quest {}", bot->GetName(),
                      data.targetGuid.ToString(), data.questId);
            WriteOffTarget(data);
            return true;
        }

        return EngageGameObject(data, go);
    }

    ClearTarget(data);
    return true;
}

bool NewRpgDoQuestAction::EngageCreature(NewRpgInfo::DoQuest& data, Creature* creature)
{
    if (IsIncompleteObjectiveEntry(data, creature->GetEntry()))
        if (Item* castItem = GetCastQuestItem(data))
            return EngageCastTarget(data, creature, castItem);

    if (data.quest && sTravelMgr.GetQuestTransformSources(data.questId).count(creature->GetEntry()))
        if (Item* item = bot->GetItemByEntry(data.quest->GetSrcItemId()))
            return EngageTransformTarget(data, creature, item);

    if (!bot->IsValidAttackTarget(creature))
    {
        // Most quests that use an item on a target have no CAST flag. Try the source item first.
        if (data.quest && data.quest->GetSrcItemId())
            if (Item* item = bot->GetItemByEntry(data.quest->GetSrcItemId()))
                if (GetItemUseSpell(item))
                    return EngageCastTarget(data, creature, item);

        // Only a gossip NPC gives speak-to credit. The bot cannot get credit from a trigger or an immune mob.
        if (creature->HasNpcFlag(UNIT_NPC_FLAG_GOSSIP))
            return EngageTalkTarget(data, creature);

        WriteOffTarget(data);
        return true;
    }

    if (creature->GetExactDist(data.targetPos) > 10.0f)
        data.targetPos = WorldPosition(bot->GetMapId(), creature->GetPositionX(), creature->GetPositionY(),
                                       creature->GetPositionZ());

    float const dist = bot->GetDistance(creature);

    // Change the target only for one at half the distance. This prevents a loop between two mobs.
    if (dist > engageRange && (!data.lastScan || GetMSTimeDiffToNow(data.lastScan) >= scanInterval))
    {
        data.lastScan = getMSTime();
        ObjectGuid const held = data.targetGuid;
        if (ScanForObjectiveTarget(data, dist * 0.5f) && data.targetGuid != held)
        {
            data.lastEngage = 0;
            LOG_DEBUG("playerbots", "[New RPG] {} switched quest target {} -> {} for quest {}", bot->GetName(),
                      held.ToString(), data.targetGuid.ToString(), data.questId);
            return true;
        }
    }

    if (dist > engageRange || !bot->IsWithinLOSInMap(creature))
    {
        if (MoveFarTo(data.targetPos))
            return true;
        return MoveRandomNear(10.0f);
    }

    return botAI->DoSpecificAction("new rpg attack quest target", Event(), true);
}

bool NewRpgDoQuestAction::EngageGameObject(NewRpgInfo::DoQuest& data, GameObject* go)
{
    if (bot->GetDistance(go) > INTERACTION_DISTANCE - 2.0f)
    {
        if (bot->isMoving())
            return false;
        return MoveTo2(WorldPosition(go));
    }

    if (bot->IsMounted())
    {
        bot->Dismount();
        return true;
    }
    if (bot->GetShapeshiftForm() != FORM_NONE)
    {
        bot->RemoveAurasByType(SPELL_AURA_MOD_SHAPESHIFT);
        return true;
    }

    // The core gives gameobject credit only for goobers. A chest gives progress through its loot.
    LootObject lootObj(bot, go->GetGUID());
    if (go->GetGoType() == GAMEOBJECT_TYPE_CHEST && !lootObj.IsEmpty())
    {
        LootObject currentTarget = AI_VALUE(LootObject, "loot target");
        bool keepCurrent = !currentTarget.IsEmpty() && currentTarget.IsLootPossible(bot) &&
                           AI_VALUE2(float, "distance", "loot target") <= sPlayerbotAIConfig.LootDistance;
        if (currentTarget.guid != go->GetGUID() && !keepCurrent)
            context->GetValue<LootObject>("loot target")->Set(LootObject(bot, go->GetGUID()));
        return AI_VALUE(LootObjectStack*, "available loot")->Add(go->GetGUID());
    }

    // Use the object one time only. A button gives credit only through a linked trap.
    WorldPacket packet(CMSG_GAMEOBJ_USE, 8);
    packet << go->GetGUID();
    bot->GetSession()->HandleGameObjectUseOpcode(packet);
    LOG_DEBUG("playerbots", "[New RPG] {} used quest gameobject {} for quest {}", bot->GetName(), go->GetEntry(),
              data.questId);
    WriteOffTarget(data);
    return true;
}

bool NewRpgDoQuestAction::EngageTalkTarget(NewRpgInfo::DoQuest& data, Creature* creature)
{
    // Do not yield while the bot moves. A different strategy would pull the bot away from the target.
    if (bot->GetDistance(creature) > INTERACTION_DISTANCE - 1.0f)
    {
        if (MoveFarTo(data.targetPos))
            return true;
        return MoveRandomNear(5.0f);
    }

    if (bot->IsMounted())
    {
        bot->Dismount();
        return true;
    }

    // Call TalkedToCreature directly for the SPEAKTO credit. The gossip handler of the core does not call it.
    bot->SetFacingToObject(creature);
    bot->TalkedToCreature(creature->GetEntry(), creature->GetGUID());
    LOG_DEBUG("playerbots", "[New RPG] {} talked to quest npc {} for quest {}", bot->GetName(), creature->GetEntry(),
              data.questId);
    WriteOffTarget(data);
    return true;
}

Item* NewRpgDoQuestAction::GetCastQuestItem(NewRpgInfo::DoQuest const& data)
{
    if (!sTravelMgr.IsCastQuest(data.questId) || !data.quest)
        return nullptr;

    uint32 itemId = data.quest->GetSrcItemId();
    if (!itemId)
        return nullptr;

    return bot->GetItemByEntry(itemId);
}

uint32 NewRpgDoQuestAction::GetItemUseSpell(Item* item)
{
    for (uint8 i = 0; i < MAX_ITEM_PROTO_SPELLS; ++i)
        if (item->GetTemplate()->Spells[i].SpellId > 0)
            return item->GetTemplate()->Spells[i].SpellId;

    return 0;
}

bool NewRpgDoQuestAction::EngageTransformTarget(NewRpgInfo::DoQuest& data, Creature* creature, Item* item)
{
    // Use the item from range. Combat stops this engine, and a bot in melee kills the mob before the transform.
    if (bot->GetDistance(creature) > transformCastRange || !bot->IsWithinLOSInMap(creature))
    {
        if (MoveFarTo(data.targetPos))
            return true;
        return MoveRandomNear(10.0f);
    }

    if (bot->IsMounted())
    {
        bot->Dismount();
        return true;
    }

    uint32 const spellId = GetItemUseSpell(item);
    if (spellId && bot->GetSpellHistory()->HasCooldown(spellId, item->GetEntry()))
        return true;

    // Do not write off the target. SmartAI changes the entry in place, so the same GUID becomes the kill target.
    bot->SetFacingToObject(creature);
    botAI->ImbueItem(item, creature);
    LOG_DEBUG("playerbots", "[New RPG] {} used quest item {} to transform npc {} for quest {}", bot->GetName(),
              item->GetEntry(), creature->GetEntry(), data.questId);
    return true;
}

bool NewRpgDoQuestAction::EngageCastTarget(NewRpgInfo::DoQuest& data, Creature* creature, Item* item)
{
    if (bot->GetDistance(creature) > INTERACTION_DISTANCE - 1.0f)
    {
        if (MoveFarTo(data.targetPos))
            return true;
        return MoveRandomNear(5.0f);
    }

    if (bot->IsMounted())
    {
        bot->Dismount();
        return true;
    }

    uint32 const spellId = GetItemUseSpell(item);
    if (spellId && bot->GetSpellHistory()->HasCooldown(spellId, item->GetEntry()))
        return true;

    bot->SetFacingToObject(creature);
    botAI->ImbueItem(item, creature);
    LOG_DEBUG("playerbots", "[New RPG] {} used quest item {} on npc {} for quest {}", bot->GetName(), item->GetEntry(),
              creature->GetEntry(), data.questId);
    WriteOffTarget(data);
    return true;
}

bool NewRpgDoQuestAction::DoCraftObjective(NewRpgInfo::DoQuest& data)
{
    if (data.objectiveIdx < QUEST_OBJECTIVES_COUNT || !data.quest)
        return false;

    uint32 const itemIdx = uint32(data.objectiveIdx) - QUEST_OBJECTIVES_COUNT;
    std::vector<QuestCraftReagent> const& craft = sTravelMgr.GetQuestCraftReagents(data.questId, itemIdx);
    if (craft.empty() || IsObjectiveCompleted(data))
        return false;

    for (QuestCraftReagent const& reagent : craft)
        if (bot->GetItemCount(reagent.item, false) < reagent.count)
            return false;

    Item* item = bot->GetItemByEntry(sTravelMgr.GetQuestCraftItem(data.questId, itemIdx));
    if (!item)
        return false;

    uint32 const spellId = GetItemUseSpell(item);
    if (!spellId || bot->GetSpellHistory()->HasCooldown(spellId, item->GetEntry()))
        return false;

    if (data.lastItemUse && GetMSTimeDiffToNow(data.lastItemUse) < QuestItemUseGrace(spellId))
        return true;

    if (bot->IsNonMeleeSpellCast(false))
        return true;

    botAI->ImbueItem(item);
    data.lastItemUse = getMSTime();
    LOG_DEBUG("playerbots", "[New RPG] {} used quest item {} to craft for quest {}", bot->GetName(), item->GetEntry(),
              data.questId);
    return true;
}

WorldObject* NewRpgDoQuestAction::SelectSummonAnchor(NewRpgInfo::DoQuest const& data,
                                                     QuestSummonAnchor const& anchor) const
{
    if (anchor.focusId)
        return FindFocusAnchor(anchor.focusId);

    if (!anchor.killAnchor)
        return FindCreatureAnchor(anchor.creature, summonCreatureAnchorRange);

    Creature* best = nullptr;
    float nearest = summonKillAnchorRange;
    for (uint32 entry : sTravelMgr.GetQuestKillSources(data.questId, uint32(data.objectiveIdx)))
    {
        Creature* candidate = FindCreatureAnchor(entry, summonKillAnchorRange);
        if (!candidate || candidate->GetGUID() == data.lastSummonAnchor)
            continue;

        float const dist = bot->GetDistance(candidate);
        if (dist < nearest)
        {
            nearest = dist;
            best = candidate;
        }
    }

    return best;
}

bool NewRpgDoQuestAction::DoSummonObjective(NewRpgInfo::DoQuest& data, QuestSummonAnchor const& anchor)
{
    if (data.objectiveIdx < 0 || data.objectiveIdx >= QUEST_OBJECTIVES_COUNT || !data.quest)
        return false;

    if ((!anchor.focusId && !anchor.creature) || IsObjectiveCompleted(data))
        return false;

    Item* item = bot->GetItemByEntry(data.quest->GetSrcItemId());
    if (!item)
        return false;

    uint32 const spellId = GetItemUseSpell(item);
    if (!spellId)
        return false;

    for (QuestCraftReagent const& reagent : sTravelMgr.GetQuestItemReagents(data.questId))
        if (bot->GetItemCount(reagent.item, false) < reagent.count)
            return false;

    // A second summon replaces the first one before its timer ends. Wait while the summoned creature is near.
    int32 const summoned = data.quest->RequiredNpcOrGo[data.objectiveIdx];
    if (anchor.summonsObjective && summoned > 0 && FindCreatureAnchor(uint32(summoned), summonTriggerNearRange))
        return false;

    if (data.lastItemUse && GetMSTimeDiffToNow(data.lastItemUse) < QuestItemUseGrace(spellId))
        return true;

    if (bot->IsNonMeleeSpellCast(false))
        return true;

    if (bot->GetSpellHistory()->HasCooldown(spellId, item->GetEntry()))
        return false;

    WorldObject* target = SelectSummonAnchor(data, anchor);
    if (!target)
        return false;

    if (bot->IsMounted())
    {
        bot->Dismount();
        return true;
    }

    bot->SetFacingToObject(target);
    botAI->ImbueItem(item);
    data.lastItemUse = getMSTime();
    data.lastSummonAnchor = target->GetGUID();
    LOG_DEBUG("playerbots", "[New RPG] {} used quest item {} at anchor {} to summon for quest {}", bot->GetName(),
              item->GetEntry(), target->GetEntry(), data.questId);
    return true;
}

GameObject* NewRpgDoQuestAction::FindFocusAnchor(uint32 focusId) const
{
    GameObject* found = nullptr;
    float nearest = FLT_MAX;

    std::list<GameObject*> gos;
    AnyGameObjectInObjectRangeCheck goCheck(bot, summonAnchorScanRange);
    Acore::GameObjectListSearcher<AnyGameObjectInObjectRangeCheck> goSearcher(bot, gos, goCheck);
    Cell::VisitObjects(bot, goSearcher, summonAnchorScanRange);
    for (GameObject* go : gos)
    {
        if (!go->isSpawned() || go->GetGoType() != GAMEOBJECT_TYPE_SPELL_FOCUS ||
            go->GetGOInfo()->spellFocus.focusId != focusId)
            continue;

        // The core accepts a caster within half of the spell focus dist (GameObjectFocusCheck).
        // Keep one yard of margin, so the bot stays in range for the full cast.
        float const useRange = std::max(float(go->GetGOInfo()->spellFocus.dist) / 2.0f - 1.0f, 2.0f);
        float const dist = bot->GetDistance(go);
        if (dist <= useRange && dist < nearest)
        {
            nearest = dist;
            found = go;
        }
    }

    return found;
}

Creature* NewRpgDoQuestAction::FindCreatureAnchor(uint32 entry, float range) const
{
    Creature* found = nullptr;
    float nearest = range;

    std::list<Creature*> creatures;
    bot->GetCreatureListWithEntryInGrid(creatures, entry, std::max(range, summonAnchorScanRange));
    for (Creature* creature : creatures)
    {
        if (!creature->IsInWorld() || !creature->IsAlive())
            continue;

        float const dist = bot->GetDistance(creature);
        if (dist < nearest)
        {
            nearest = dist;
            found = creature;
        }
    }

    return found;
}

uint32 NewRpgDoQuestAction::QuestItemUseGrace(uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    return std::max<uint32>(2000, (info ? info->CalcCastTime() : 0) + 1000);
}

bool NewRpgDoQuestAction::DoExploreObjective(NewRpgInfo::DoQuest& data)
{
    Quest const* quest = data.quest;
    if (!quest || !quest->HasSpecialFlag(QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT))
        return false;

    // Explored is not part of the objective counts. When it is set, only a scripted event remains.
    QuestStatusData const* q_status = GetQuestStatus(data.questId);
    if (!q_status || q_status->Explored)
        return false;

    uint32 triggerId = sTravelMgr.GetQuestAreaTrigger(data.questId);
    if (!triggerId)
        return false;

    AreaTrigger const* at = sObjectMgr->GetAreaTrigger(triggerId);
    if (!at || at->map != bot->GetMapId())
        return false;

    // HandleAreaTriggerOpcode checks the radius again and calls AreaExploredOrEventHappens.
    if (bot->IsInAreaTriggerRadius(at, 0.0f))
    {
        WorldPacket p(CMSG_AREATRIGGER);
        p << triggerId;
        p.rpos(0);
        bot->GetSession()->HandleAreaTriggerOpcode(p);
        LOG_DEBUG("playerbots", "[New RPG] {} fired area trigger {} for quest {}", bot->GetName(), triggerId,
                  data.questId);
        return true;
    }

    WorldPosition pos(at->map, at->x, at->y, at->z);
    if (bot->GetDistance(pos) > 10.0f)
    {
        if (MoveFarTo(pos))
            return true;
        return MoveRandomNear(10.0f);
    }
    return MoveRandomNear(5.0f);
}

bool NewRpgDoQuestAction::DoIncompleteQuest(NewRpgInfo::DoQuest& data)
{
    uint32 questId = data.questId;

    if (data.pos != WorldPosition() && IsObjectiveCompleted(data))
    {
        botAI->DoSpecificAction("add all loot", Event(), true);
        data.triedSpawns.clear();
        data.visited.clear();
        ResetObjectiveSpawn(data);
    }

    if (HoldForLoot(data))
        return false;

    if (botAI->rpgInfo.HasStatusPersisted(questStayTime + data.longestTravelTime))
    {
        botAI->lowPriorityQuest.insert(questId);
        botAI->RecordQuestAbandoned(questId, QuestAbandonReason::NoProgress);
        LOG_DEBUG("playerbots", "[New RPG] {} marked as abandoned quest {} (quest budget)", bot->GetName(), questId);
        botAI->rpgInfo.ChangeToIdle();
        return true;
    }

    if (data.pos == WorldPosition())
    {
        if (!SelectObjectiveSpawn(data))
        {
            if (DoExploreObjective(data))
                return true;
            if (SelectObjectivePoi(data))
            {
                LOG_DEBUG("playerbots", "[New RPG] {} quest {} objective {}: no spawn in reach, POI fallback",
                          bot->GetName(), questId, data.objectiveIdx);
                return true;
            }
            LOG_DEBUG("playerbots", "[New RPG] {} gave up quest {}: no spawn and no POI in reach on map {}",
                      bot->GetName(), questId, bot->GetMapId());
            botAI->rpgInfo.ChangeToIdle();
            return true;
        }
        LOG_DEBUG("playerbots", "[New RPG] {} quest {} heading to objective {} spawn at {} yd", bot->GetName(), questId,
                  data.objectiveIdx, uint32(bot->GetDistance(data.pos)));
        return true;
    }

    // The timer starts when the bot selects the spawn, because the bot cannot reach some spawns.
    if (data.spawnSince && GetMSTimeDiffToNow(data.spawnSince) >= poiStayTime + data.travelTime)
    {
        LOG_DEBUG("playerbots", "[New RPG] {} quest {} objective {}: {} after {} s at this spawn, {} tried",
                  bot->GetName(), questId, data.objectiveIdx, HasObjectiveProgress(data) ? "progress" : "nothing",
                  (poiStayTime + data.travelTime) / 1000, data.triedSpawns.size());

        if (!HasObjectiveProgress(data))
        {
            if (data.spawnGuid)
                data.triedSpawns.insert(data.spawnGuid);
        }
        else
        {
            data.triedSpawns.clear();
            data.visited.clear();
        }
        ResetObjectiveSpawn(data);
        return true;
    }

    QuestSummonAnchor const anchor = data.objectiveIdx >= 0
                                         ? sTravelMgr.GetQuestSummonAnchor(data.questId, uint32(data.objectiveIdx))
                                         : QuestSummonAnchor{};

    // Use the item on a kill anchor before the fight starts.
    if (anchor.killAnchor && DoSummonObjective(data, anchor))
        return true;

    if (data.targetGuid)
        return EngageTarget(data);

    if (!data.lastScan || GetMSTimeDiffToNow(data.lastScan) >= scanInterval)
    {
        data.lastScan = getMSTime();
        if (ScanForObjectiveTarget(data, objectiveScanRange))
            return EngageTarget(data);
    }

    if (DoCraftObjective(data))
        return true;

    if (DoSummonObjective(data, anchor))
        return true;

    if (bot->GetDistance(data.pos) > 10.0f)
    {
        if (MoveFarTo(data.pos))
            return true;
        return MoveRandomNear(10.0f);
    }

    // Wait for one scan interval after arrival, because the grid cell can be newly loaded.
    if (!data.lastReachPOI)
    {
        data.lastReachPOI = getMSTime();
        return true;
    }

    if (GetMSTimeDiffToNow(data.lastReachPOI) < scanInterval)
        return true;

    if (data.poiFallback)
        return MoveRandomNear(8.0f);

    LOG_DEBUG("playerbots", "[New RPG] {} quest {} objective {}: arrived, nothing in range - next spawn",
              bot->GetName(), questId, data.objectiveIdx);
    data.triedSpawns.insert(data.spawnGuid);
    ResetObjectiveSpawn(data);
    return true;
}

bool NewRpgDoQuestAction::DoCompletedQuest(NewRpgInfo::DoQuest& data)
{
    uint32 questId = data.questId;
    Quest const* quest = data.quest;

    if (data.objectiveIdx != -1)
    {
        // Add the loot now. The bot leaves before the random "add all loot" trigger occurs.
        botAI->DoSpecificAction("add all loot", Event(), true);
        ClearTarget(data);
        // "attack anything" has a higher priority than this action and would stop the turn-in walk.
        data.poiFallback = false;
        BroadcastHelper::BroadcastQuestUpdateComplete(botAI, bot, quest);
        botAI->RecordQuestCompleted(questId);
        data.lastReachPOI = 0;
        data.objectiveIdx = -1;
        data.spawnGuid = 0;
        data.pos = WorldPosition();
        data.triedSpawns.clear();
    }

    if (data.pos == WorldPosition())
    {
        if (SelectQuestEnder(data))
        {
            LOG_DEBUG("playerbots", "[New RPG] {} quest {} complete, turn-in at ender spawn {} yd away ({} tried)",
                      bot->GetName(), questId, uint32(bot->GetDistance(data.pos)), data.triedSpawns.size());
        }
        else
        {
            std::vector<POIInfo> poiInfo;
            if (!GetQuestPOIPosAndObjectiveIdx(questId, poiInfo, true))
            {
                LOG_DEBUG("playerbots",
                          "[New RPG] {} quest {} complete but no turn-in in reach on map {}: "
                          "{} ender entries indexed ({} spawns tried), no POI either",
                          bot->GetName(), questId, bot->GetMapId(), sTravelMgr.GetQuestEnderEntries(questId).size(),
                          data.triedSpawns.size());
                botAI->rpgInfo.ChangeToIdle();
                return false;
            }
            assert(poiInfo.size() > 0);
            data.pos = WorldPosition(bot->GetMapId(), poiInfo[0].pos.x, poiInfo[0].pos.y, poiInfo[0].z);
            LOG_DEBUG("playerbots",
                      "[New RPG] {} quest {} complete, turn-in POI {} yd away ({} ender entries, "
                      "{} spawns tried)",
                      bot->GetName(), questId, uint32(bot->GetDistance(data.pos)),
                      sTravelMgr.GetQuestEnderEntries(questId).size(), data.triedSpawns.size());
        }
        AllowTravelTime(data);
    }

    if (HoldForLoot(data))
        return false;

    if (bot->GetDistance(data.pos) > 10.0f && !data.lastReachPOI)
    {
        if (MoveFarTo(data.pos))
            return true;
        return MoveRandomNear(10.0f);
    }

    // SearchQuestGiverAndAcceptOrReward does the hand-in.
    if (!data.lastReachPOI)
    {
        data.lastReachPOI = getMSTime();
        LOG_DEBUG("playerbots", "[New RPG] {} reached turn-in for quest {}, waiting on the hand-in", bot->GetName(),
                  questId);
        return true;
    }
    if (data.spawnGuid && GetMSTimeDiffToNow(data.lastReachPOI) >= enderWaitTime)
    {
        LOG_DEBUG("playerbots", "[New RPG] {} nobody took quest {} at this ender spawn, trying the next",
                  bot->GetName(), questId);
        data.triedSpawns.insert(data.spawnGuid);
        data.spawnGuid = 0;
        data.pos = WorldPosition();
        data.lastReachPOI = 0;
        return true;
    }

    if (GetMSTimeDiffToNow(data.lastReachPOI) >= poiStayTime)
    {
        // For example, the bot cannot hand in a quest to a gameobject.
        /// @TODO: It may be better to make lowPriorityQuest a global set shared by all bots (or saved in db)
        botAI->lowPriorityQuest.insert(questId);
        botAI->RecordQuestAbandoned(questId, QuestAbandonReason::CannotTurnIn);
        LOG_DEBUG("playerbots", "[New RPG] {} marked as abandoned quest {}", bot->GetName(), questId);
        botAI->rpgInfo.ChangeToIdle();
        return true;
    }
    return false;
}
