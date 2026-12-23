/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdlib>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "DatabaseEnv.h"
#include "Log.h"
#include "LootMgr.h"
#include "LootValues.h"
#include "MapMgr.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Playerbots.h"
#include "QuestLevelRules.h"
#include "SmartScriptMgr.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Timer.h"
#include "TravelMgr.h"

// All entries that a spawn point can hold: the base entry and two creature_multispawn alternates.
// The respawn selects one of them. 0 = no alternate.
static std::array<uint32, 3> SpawnEntries(CreatureData const& creData)
{
    return {creData.id, creData.id2, creData.id3};
}

// With more spawns than this, an item objective is a world drop and has no useful spawn.
static constexpr size_t MAX_ITEM_OBJECTIVE_SPAWNS = 500;

static uint32 GetItemSpell(uint32 itemId)
{
    ItemTemplate const* proto = itemId ? sObjectMgr->GetItemTemplate(itemId) : nullptr;
    if (!proto)
        return 0;

    for (auto const& spell : proto->Spells)
        if (spell.SpellId > 0)
            return spell.SpellId;

    return 0;
}

static uint32 GetSrcItemSpell(Quest const* quest) { return GetItemSpell(quest->GetSrcItemId()); }

// Maps a spell to (pre, post) entries: SMART_EVENT_SPELLHIT (8) with SMART_ACTION_UPDATE_TEMPLATE (36).
static std::unordered_map<uint32, std::vector<std::pair<uint32, uint32>>> LoadSpellTransforms()
{
    std::unordered_map<uint32, std::vector<std::pair<uint32, uint32>>> transforms;
    QueryResult result = WorldDatabase.Query(
        "SELECT entryorguid, event_param1, action_param1 FROM smart_scripts "
        "WHERE source_type = 0 AND event_type = 8 AND action_type = 36 "
        "AND entryorguid > 0 AND event_param1 > 0 AND action_param1 > 0");
    if (!result)
        return transforms;

    do
    {
        Field* fields = result->Fetch();
        transforms[fields[1].Get<uint32>()].emplace_back(fields[0].Get<uint32>(), fields[2].Get<uint32>());
    } while (result->NextRow());

    return transforms;
}

// target_type 19 = SMART_TARGET_CLOSEST_CREATURE. It links a summoned trigger and the NPC that reacts to it.
// The bot must use the item near one of the two.
static std::unordered_map<uint32, std::vector<uint32>> LoadSmartAnchorHints(
    std::unordered_map<uint32, std::vector<uint32>>& deathAnchors)
{
    std::unordered_map<uint32, std::vector<uint32>> hints;
    QueryResult result = WorldDatabase.Query(
        "SELECT entryorguid, target_param1, event_type FROM smart_scripts "
        "WHERE source_type = 0 AND target_type = 19 AND entryorguid > 0 AND target_param1 > 0 "
        "AND entryorguid <> target_param1");
    if (!result)
        return hints;

    do
    {
        Field* fields = result->Fetch();
        uint32 const owner = fields[0].Get<uint32>();
        uint32 const target = fields[1].Get<uint32>();
        hints[owner].push_back(target);
        hints[target].push_back(owner);

        // A reactor with a death event gives the credit only when the bot kills it.
        if (fields[2].Get<uint32>() == SMART_EVENT_DEATH)
            deathAnchors[target].push_back(owner);
    } while (result->NextRow());

    return hints;
}

static uint32 SpellKillCreditEntry(uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info)
        return 0;

    for (uint8 e = 0; e < MAX_SPELL_EFFECTS; ++e)
        if ((info->Effects[e].Effect == SPELL_EFFECT_KILL_CREDIT ||
             info->Effects[e].Effect == SPELL_EFFECT_KILL_CREDIT2) &&
            info->Effects[e].MiscValue > 0)
            return uint32(info->Effects[e].MiscValue);

    return 0;
}

static uint32 SpellSummonEntry(uint32 spellId)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info)
        return 0;

    for (uint8 e = 0; e < MAX_SPELL_EFFECTS; ++e)
        if (info->Effects[e].Effect == SPELL_EFFECT_SUMMON && info->Effects[e].MiscValue > 0)
            return uint32(info->Effects[e].MiscValue);

    return 0;
}

// action 11 = SMART_ACTION_CAST, 33 = SMART_ACTION_CALL_KILLEDMONSTER.
static std::unordered_map<uint32, std::vector<uint32>> LoadObjectiveKillSources()
{
    std::unordered_map<uint32, std::vector<uint32>> sources;
    QueryResult result = WorldDatabase.Query(
        "SELECT entryorguid, action_type, action_param1 FROM smart_scripts "
        "WHERE source_type = 0 AND action_type IN (11, 33) AND entryorguid > 0 "
        "AND action_param1 > 0");
    if (!result)
        return sources;

    do
    {
        Field* fields = result->Fetch();
        uint32 const owner = fields[0].Get<uint32>();
        uint32 const param = fields[2].Get<uint32>();

        uint32 wanted = 0;
        if (fields[1].Get<uint32>() == 33)
            wanted = param;
        else if (uint32 credited = SpellKillCreditEntry(param))
            wanted = credited;
        else
            wanted = SpellSummonEntry(param);

        if (wanted && wanted != owner)
            sources[wanted].push_back(owner);
    } while (result->NextRow());

    return sources;
}

static bool SpellCraftsItem(uint32 spellId, uint32 itemId, std::vector<QuestCraftReagent>& reagents)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId);
    if (!info)
        return false;

    bool creates = false;
    for (uint8 e = 0; e < MAX_SPELL_EFFECTS; ++e)
        if (info->Effects[e].Effect == SPELL_EFFECT_CREATE_ITEM && info->Effects[e].ItemType == itemId)
            creates = true;

    if (!creates)
        return false;

    for (uint8 r = 0; r < MAX_SPELL_REAGENTS; ++r)
        if (info->Reagent[r] > 0 && info->ReagentCount[r] > 0)
            reagents.push_back({uint32(info->Reagent[r]), info->ReagentCount[r]});

    return !reagents.empty();
}

static uint32 FindCraftReagents(Quest const* quest, uint32 itemId, std::vector<QuestCraftReagent>& reagents)
{
    if (SpellCraftsItem(GetItemSpell(quest->GetSrcItemId()), itemId, reagents))
        return quest->GetSrcItemId();

    for (uint8 i = 0; i < QUEST_SOURCE_ITEM_IDS_COUNT; ++i)
        if (SpellCraftsItem(GetItemSpell(quest->ItemDrop[i]), itemId, reagents))
            return quest->ItemDrop[i];

    return 0;
}

// 17 = CONDITION_SOURCE_TYPE_SPELL, 29 = CONDITION_NEAR_CREATURE.
static std::unordered_map<uint32, uint32> LoadSpellNearCreature()
{
    std::unordered_map<uint32, uint32> nearCreature;
    QueryResult result = WorldDatabase.Query(
        "SELECT SourceEntry, ConditionValue1 FROM conditions "
        "WHERE SourceTypeOrReferenceId = 17 AND ConditionTypeOrReference = 29 "
        "AND NegativeCondition = 0 AND ConditionValue1 > 0");
    if (!result)
        return nearCreature;

    do
    {
        Field* fields = result->Fetch();
        nearCreature[fields[0].Get<uint32>()] = fields[1].Get<uint32>();
    } while (result->NextRow());

    return nearCreature;
}

static void CollectWantedDrops(LootTemplateAccess const* loot, std::unordered_set<uint32> const& wanted, int32 entry,
                               std::unordered_map<uint32, std::vector<int32>>& dropSources, uint32 depth = 0)
{
    // The depth limit prevents an endless loop on a cyclic reference table.
    if (!loot || depth > 3)
        return;

    for (auto const& item : loot->Entries)
    {
        // A reference can be negative. The core uses the absolute value.
        if (item->reference)
        {
            CollectWantedDrops(reinterpret_cast<LootTemplateAccess const*>(
                                   LootTemplates_Reference.GetLootFor(uint32(std::abs(item->reference)))),
                               wanted, entry, dropSources, depth + 1);
            continue;
        }

        if (wanted.count(item->itemid))
            dropSources[item->itemid].push_back(entry);
    }
}

// Adapted from the CMaNGOS playerbots project (https://github.com/cmangos/playerbots), GPL v2.
uint32 TravelMgr::GetAreaLevel(uint32 areaId) const
{
    AreaTableEntry const* area = sAreaTableStore.LookupEntry(areaId);
    if (!area || (area->flags & AREA_FLAG_CAPITAL))
        return 0;

    if (area->area_level > 0)
        return uint32(area->area_level);

    auto bracket = zone2LevelBracket.find(area->zone ? area->zone : area->ID);
    return bracket != zone2LevelBracket.end() ? bracket->second.low : 0;
}

void TravelMgr::FileSpawnAreaLevel(GuidPosition const& spawn)
{
    if (spawnAreaLevels.count(spawn.GetRawValue()))
        return;

    Map* map = sMapMgr->FindMap(spawn.GetMapId(), 0);
    if (!map)
        return;

    spawnAreaLevels[spawn.GetRawValue()] = GetAreaLevel(
        map->GetAreaId(PHASEMASK_NORMAL, spawn.GetPositionX(), spawn.GetPositionY(), spawn.GetPositionZ()));
}

void TravelMgr::FileSpawnPositions(std::unordered_map<int32, std::vector<std::pair<uint32, uint32>>> const& entryMap)
{
    for (auto const& [spawnId, creData] : sObjectMgr->GetAllCreatureData())
    {
        // File the spawn under each wanted entry, because the respawn selects which entry appears.
        for (uint32 entry : SpawnEntries(creData))
        {
            if (!entry || !entryMap.count(int32(entry)))
                continue;

            GuidPosition const spawn(creData);
            entrySpawns[int32(entry)][creData.mapid].push_back(spawn);
            FileSpawnAreaLevel(spawn);
        }
    }

    for (auto const& [spawnId, goData] : sObjectMgr->GetAllGOData())
    {
        if (!entryMap.count(-int32(goData.id)))
            continue;

        GuidPosition const spawn(goData);
        entrySpawns[-int32(goData.id)][goData.mapid].push_back(spawn);
        FileSpawnAreaLevel(spawn);
    }
}

size_t TravelMgr::GetEntrySpawnCount(int32 entry) const
{
    auto it = entrySpawns.find(entry);
    if (it == entrySpawns.end())
        return 0;

    size_t total = 0;
    for (auto const& [mapId, positions] : it->second)
        total += positions.size();

    return total;
}

void TravelMgr::FileObjectiveEntries(std::unordered_map<int32, std::vector<std::pair<uint32, uint32>>> const& entryMap)
{
    uint32 constexpr firstItemFlag = 1u << QUEST_OBJECTIVES_COUNT;

    std::unordered_map<int32, std::vector<std::pair<uint32, uint32>>> spawned;
    for (auto const& [entry, wants] : entryMap)
    {
        if (!entrySpawns.count(entry))
            continue;

        std::vector<std::pair<uint32, uint32>> objectives = wants;
        std::sort(objectives.begin(), objectives.end());
        objectives.erase(std::unique(objectives.begin(), objectives.end()), objectives.end());
        spawned.emplace(entry, std::move(objectives));
    }

    // The world drop limit applies to the total spawns of the objective, not to each dropper.
    std::unordered_map<uint32, std::unordered_map<uint32, size_t>> spawnTotals;
    for (auto const& [entry, wants] : spawned)
        for (auto const& [questId, flag] : wants)
            spawnTotals[questId][flag] += GetEntrySpawnCount(entry);

    for (auto const& [entry, wants] : spawned)
    {
        for (auto const& [questId, flag] : wants)
        {
            if (flag >= firstItemFlag && spawnTotals[questId][flag] > MAX_ITEM_OBJECTIVE_SPAWNS)
                continue;

            questObjectiveEntries[questId][flag].push_back(entry);
        }
    }
}

void TravelMgr::PrepareQuestObjectiveIndex()
{
    LOG_INFO("server.loading", "Loading quest objective spawn index...");
    uint32 const startMSTime = getMSTime();

    entrySpawns.clear();
    spawnAreaLevels.clear();
    questObjectiveEntries.clear();
    questEnderEntries.clear();
    questTransformSources.clear();
    questSummonAnchors.clear();
    questKillSources.clear();
    questItemReagents.clear();
    questCraftReagents.clear();
    questCraftItems.clear();
    castQuests.clear();
    questAreaTriggers.clear();

    std::unordered_map<int32, std::vector<std::pair<uint32, uint32>>> entryMap;
    std::unordered_set<uint32> questItems;

    // A quest ender gets an empty list: the index keeps its spawn positions but no objective.
    for (auto const& [entry, questId] : *sObjectMgr->GetCreatureQuestInvolvedRelationMap())
    {
        questEnderEntries[questId].push_back(int32(entry));
        entryMap[int32(entry)];
    }

    for (auto const& [entry, questId] : *sObjectMgr->GetGOQuestInvolvedRelationMap())
    {
        questEnderEntries[questId].push_back(-int32(entry));
        entryMap[-int32(entry)];
    }
    for (auto const& [questId, quest] : sObjectMgr->GetQuestTemplates())
    {
        for (uint32 idx = 0; idx < QUEST_OBJECTIVES_COUNT; ++idx)
        {
            int32 const entry = quest->RequiredNpcOrGo[idx];
            if (entry && quest->RequiredNpcOrGoCount[idx])
                entryMap[entry].emplace_back(questId, 1u << idx);
        }

        uint32 const srcSpellId = GetSrcItemSpell(quest);

        if (SpellInfo const* srcSpell = sSpellMgr->GetSpellInfo(srcSpellId))
            for (uint8 r = 0; r < MAX_SPELL_REAGENTS; ++r)
                if (srcSpell->Reagent[r] > 0 && srcSpell->ReagentCount[r] > 0)
                    questItemReagents[questId].push_back({uint32(srcSpell->Reagent[r]), srcSpell->ReagentCount[r]});

        for (uint32 i = 0; i < QUEST_ITEM_OBJECTIVES_COUNT; ++i)
        {
            if (!quest->RequiredItemId[i] || !quest->RequiredItemCount[i])
                continue;

            questItems.insert(quest->RequiredItemId[i]);

            std::vector<QuestCraftReagent> reagents;
            uint32 const crafter = FindCraftReagents(quest, quest->RequiredItemId[i], reagents);
            if (reagents.empty())
                continue;

            for (QuestCraftReagent const& reagent : reagents)
                questItems.insert(reagent.item);

            questItems.insert(crafter);

            questCraftReagents[questId][i] = std::move(reagents);
            questCraftItems[questId][i] = crafter;
        }
    }

    std::unordered_map<uint32, std::vector<int32>> dropSources;
    if (!questItems.empty())
    {
        if (CreatureTemplateContainer const* creatures = sObjectMgr->GetCreatureTemplates())
        {
            for (auto const& [entry, tmpl] : *creatures)
                CollectWantedDrops(
                    DropMapValue::GetLootTemplate(ObjectGuid::Create<HighGuid::Unit>(entry, uint32(1)), LOOT_CORPSE),
                    questItems, int32(entry), dropSources);
        }

        if (GameObjectTemplateContainer const* gos = sObjectMgr->GetGameObjectTemplates())
        {
            for (auto const& [entry, tmpl] : *gos)
                CollectWantedDrops(DropMapValue::GetLootTemplate(
                                       ObjectGuid::Create<HighGuid::GameObject>(entry, uint32(1)), LOOT_CORPSE),
                                   questItems, -int32(entry), dropSources);
        }
    }

    std::unordered_set<uint32> spawnedEntries;
    for (auto const& [spawnId, creData] : sObjectMgr->GetAllCreatureData())
        for (uint32 entry : SpawnEntries(creData))
            if (entry)
                spawnedEntries.insert(entry);

    auto const spellTransforms = LoadSpellTransforms();

    std::unordered_map<uint32, std::vector<uint32>> focusObjects;
    if (GameObjectTemplateContainer const* gos = sObjectMgr->GetGameObjectTemplates())
        for (auto const& [goEntry, goInfo] : *gos)
            if (goInfo.type == GAMEOBJECT_TYPE_SPELL_FOCUS && goInfo.spellFocus.focusId)
                focusObjects[goInfo.spellFocus.focusId].push_back(goEntry);

    std::unordered_map<uint32, std::vector<uint32>> deathAnchors;
    auto const smartAnchorHints = LoadSmartAnchorHints(deathAnchors);
    auto const objectiveKillSources = LoadObjectiveKillSources();
    auto const spellNearCreature = LoadSpellNearCreature();

    for (auto const& [questId, quest] : sObjectMgr->GetQuestTemplates())
    {
        uint32 const srcSpellId = GetSrcItemSpell(quest);
        SpellInfo const* srcSpell = sSpellMgr->GetSpellInfo(srcSpellId);
        auto const craftIt = questCraftReagents.find(questId);

        for (uint32 i = 0; i < QUEST_ITEM_OBJECTIVES_COUNT; ++i)
        {
            if (!quest->RequiredItemId[i] || !quest->RequiredItemCount[i])
                continue;

            std::vector<uint32> wanted{quest->RequiredItemId[i]};
            if (craftIt != questCraftReagents.end() && !craftIt->second[i].empty())
            {
                wanted.clear();
                for (QuestCraftReagent const& reagent : craftIt->second[i])
                    wanted.push_back(reagent.item);

                if (uint32 const crafter = GetQuestCraftItem(questId, i); crafter && crafter != quest->GetSrcItemId())
                    wanted.push_back(crafter);
            }

            uint32 const flag = 1u << (QUEST_OBJECTIVES_COUNT + i);
            for (uint32 wantedItem : wanted)
            {
                auto src = dropSources.find(wantedItem);
                if (src == dropSources.end())
                    continue;

                for (int32 entry : src->second)
                {
                    // A dropper with no spawn exists only after the quest item transforms a creature.
                    // Index the spawned creature from before the transform.
                    if (entry > 0 && !spawnedEntries.count(uint32(entry)))
                    {
                        auto tf = spellTransforms.find(srcSpellId);
                        if (tf == spellTransforms.end())
                            continue;

                        for (auto const& [pre, post] : tf->second)
                        {
                            if (post != uint32(entry) || !spawnedEntries.count(pre))
                                continue;

                            entryMap[int32(pre)].emplace_back(questId, flag);
                            questTransformSources[questId].insert(pre);
                        }
                        continue;
                    }

                    entryMap[entry].emplace_back(questId, flag);
                }
            }
        }

        for (uint32 idx = 0; idx < QUEST_OBJECTIVES_COUNT; ++idx)
        {
            int32 const entry = quest->RequiredNpcOrGo[idx];
            if (entry <= 0 || !quest->RequiredNpcOrGoCount[idx])
                continue;

            uint32 const flag = 1u << idx;
            bool const objectiveSpawned = spawnedEntries.count(uint32(entry)) != 0;

            std::vector<uint32> credits;
            if (!objectiveSpawned)
            {
                auto addCredit = [&credits, &spawnedEntries](uint32 source)
                {
                    if (spawnedEntries.count(source) &&
                        std::find(credits.begin(), credits.end(), source) == credits.end())
                        credits.push_back(source);
                };

                if (auto it = objectiveKillSources.find(uint32(entry)); it != objectiveKillSources.end())
                    for (uint32 source : it->second)
                        addCredit(source);

                if (auto it = deathAnchors.find(uint32(entry)); it != deathAnchors.end())
                    for (uint32 source : it->second)
                        addCredit(source);

                for (uint32 source : credits)
                    entryMap[int32(source)].emplace_back(questId, flag);

                if (!credits.empty())
                    questKillSources[questId][idx] = credits;
            }

            if (!srcSpell)
                continue;

            bool summoned = false;
            for (uint8 e = 0; e < MAX_SPELL_EFFECTS; ++e)
                if (srcSpell->Effects[e].Effect == SPELL_EFFECT_SUMMON && srcSpell->Effects[e].MiscValue == entry)
                    summoned = true;

            // The spell focus has priority. The core requires it, also when the objective has a spawn.
            if (srcSpell->RequiresSpellFocus)
            {
                questSummonAnchors[questId][idx].focusId = srcSpell->RequiresSpellFocus;
                questSummonAnchors[questId][idx].summonsObjective = summoned;
                if (!objectiveSpawned)
                    for (uint32 goEntry : focusObjects[srcSpell->RequiresSpellFocus])
                        entryMap[-int32(goEntry)].emplace_back(questId, flag);
                continue;
            }

            if (!summoned || objectiveSpawned)
                continue;

            uint32 anchor = 0;
            if (auto it = spellNearCreature.find(srcSpellId);
                it != spellNearCreature.end() && spawnedEntries.count(it->second))
                anchor = it->second;

            if (!anchor)
                if (auto it = smartAnchorHints.find(uint32(entry)); it != smartAnchorHints.end())
                    for (uint32 hint : it->second)
                        if (spawnedEntries.count(hint))
                        {
                            anchor = hint;
                            break;
                        }

            if (!anchor && !credits.empty())
                anchor = credits.front();

            if (!anchor)
                continue;

            bool const killAnchor = std::find(credits.begin(), credits.end(), anchor) != credits.end();
            questSummonAnchors[questId][idx].creature = anchor;
            questSummonAnchors[questId][idx].killAnchor = killAnchor;
            questSummonAnchors[questId][idx].summonsObjective = true;
            if (!killAnchor)
                entryMap[int32(anchor)].emplace_back(questId, flag);
        }
    }

    FileSpawnPositions(entryMap);
    FileObjectiveEntries(entryMap);

    if (QueryResult result =
            WorldDatabase.Query("SELECT ID FROM quest_template_addon WHERE (SpecialFlags & 0x20) <> 0"))
        do
        {
            castQuests.insert((*result)[0].Get<uint32>());
        } while (result->NextRow());

    // ObjectMgr has only the trigger to quest index, so read the quest to trigger pairs from the table.
    if (QueryResult result = WorldDatabase.Query("SELECT id, quest FROM areatrigger_involvedrelation ORDER BY id"))
        do
        {
            questAreaTriggers[(*result)[1].Get<uint32>()] = (*result)[0].Get<uint32>();
        } while (result->NextRow());

    LOG_INFO("server.loading", ">> Loaded quest objective spawn index in {} ms", GetMSTimeDiffToNow(startMSTime));
}

std::vector<int32> const& TravelMgr::GetQuestObjectiveEntries(uint32 questId, uint32 objectiveFlag) const
{
    static std::vector<int32> const empty;
    auto quest = questObjectiveEntries.find(questId);
    if (quest == questObjectiveEntries.end())
        return empty;

    auto flag = quest->second.find(objectiveFlag);
    return flag != quest->second.end() ? flag->second : empty;
}

std::vector<GuidPosition> const& TravelMgr::GetEntrySpawns(int32 entry, uint32 mapId) const
{
    static std::vector<GuidPosition> const empty;
    auto it = entrySpawns.find(entry);
    if (it == entrySpawns.end())
        return empty;

    auto onMap = it->second.find(mapId);
    return onMap != it->second.end() ? onMap->second : empty;
}

std::vector<int32> const& TravelMgr::GetQuestEnderEntries(uint32 questId) const
{
    static std::vector<int32> const empty;
    auto it = questEnderEntries.find(questId);
    return it != questEnderEntries.end() ? it->second : empty;
}

std::unordered_set<uint32> const& TravelMgr::GetQuestTransformSources(uint32 questId) const
{
    static std::unordered_set<uint32> const empty;
    auto it = questTransformSources.find(questId);
    return it != questTransformSources.end() ? it->second : empty;
}

QuestSummonAnchor TravelMgr::GetQuestSummonAnchor(uint32 questId, uint32 objectiveIdx) const
{
    if (objectiveIdx >= QUEST_OBJECTIVES_COUNT)
        return {};

    auto it = questSummonAnchors.find(questId);
    return it != questSummonAnchors.end() ? it->second[objectiveIdx] : QuestSummonAnchor{};
}

std::vector<QuestCraftReagent> const& TravelMgr::GetQuestItemReagents(uint32 questId) const
{
    static std::vector<QuestCraftReagent> const empty;
    auto it = questItemReagents.find(questId);
    return it != questItemReagents.end() ? it->second : empty;
}

std::vector<QuestCraftReagent> const& TravelMgr::GetQuestCraftReagents(uint32 questId, uint32 itemObjectiveIdx) const
{
    static std::vector<QuestCraftReagent> const empty;
    if (itemObjectiveIdx >= QUEST_ITEM_OBJECTIVES_COUNT)
        return empty;

    auto it = questCraftReagents.find(questId);
    return it != questCraftReagents.end() ? it->second[itemObjectiveIdx] : empty;
}

uint32 TravelMgr::GetQuestCraftItem(uint32 questId, uint32 itemObjectiveIdx) const
{
    if (itemObjectiveIdx >= QUEST_ITEM_OBJECTIVES_COUNT)
        return 0;

    auto it = questCraftItems.find(questId);
    return it != questCraftItems.end() ? it->second[itemObjectiveIdx] : 0;
}

std::vector<uint32> const& TravelMgr::GetQuestKillSources(uint32 questId, uint32 objectiveIdx) const
{
    static std::vector<uint32> const empty;
    if (objectiveIdx >= QUEST_OBJECTIVES_COUNT)
        return empty;

    auto it = questKillSources.find(questId);
    return it != questKillSources.end() ? it->second[objectiveIdx] : empty;
}

bool TravelMgr::IsCastQuest(uint32 questId) const { return castQuests.count(questId) != 0; }

uint32 TravelMgr::GetQuestAreaTrigger(uint32 questId) const
{
    auto it = questAreaTriggers.find(questId);
    return it == questAreaTriggers.end() ? 0 : it->second;
}

AreaTrigger const* TravelMgr::SelectQuestAreaTrigger(Player* bot, uint32 questId, bool ordered) const
{
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    if (!quest || !quest->HasSpecialFlag(QUEST_SPECIAL_FLAGS_EXPLORATION_OR_EVENT))
        return nullptr;

    // Explored is not part of the objective counts. When it is set, only a scripted event remains.
    auto const& statusMap = bot->getQuestStatusMap();
    auto const status = statusMap.find(questId);
    if (status == statusMap.end() || status->second.Explored)
        return nullptr;

    uint32 const triggerId = GetQuestAreaTrigger(questId);
    AreaTrigger const* at = triggerId ? sObjectMgr->GetAreaTrigger(triggerId) : nullptr;
    if (!at || at->map != bot->GetMapId())
        return nullptr;

    if (ordered)
        return at;

    if (bot->GetDistance(at->x, at->y, at->z) >= GetQuestTravelRange(bot))
        return nullptr;

    if (!IsQuestAreaAllowed(bot, bot->GetMap()->GetAreaId(bot->GetPhaseMask(), at->x, at->y, at->z)))
        return nullptr;

    return at;
}

static bool IsAreaLevelAllowed(Player* bot, uint32 areaLevel)
{
    uint32 const botLevel = std::max<uint32>(bot->GetLevel(), QUEST_AREA_MIN_BOT_LEVEL);
    return areaLevel <= botLevel + uint32(QUEST_MAX_LEVELS_ABOVE_BOT);
}

float TravelMgr::GetQuestTravelRange(Player* bot)
{
    float const level = float(bot->GetLevel());
    return std::min(QUEST_TRAVEL_RANGE_BASE + QUEST_TRAVEL_RANGE_PER_LEVEL_SQ * level * level, QUEST_TRAVEL_RANGE_MAX);
}

bool TravelMgr::IsQuestAreaAllowed(Player* bot, uint32 areaId) const
{
    return IsAreaLevelAllowed(bot, GetAreaLevel(areaId));
}

GuidPosition const* TravelMgr::FindNearestSpawn(Player* bot, std::vector<int32> const& entries,
                                                std::unordered_set<uint64> const& triedSpawns, bool ordered,
                                                float& nearestDist) const
{
    GuidPosition const* nearest = nullptr;
    for (int32 entry : entries)
    {
        for (GuidPosition const& pos : GetEntrySpawns(entry, bot->GetMapId()))
        {
            if (triedSpawns.count(pos.GetRawValue()))
                continue;

            float const dist = bot->GetDistance(pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ());
            if (dist >= nearestDist)
                continue;

            if (!ordered)
            {
                auto areaLevel = spawnAreaLevels.find(pos.GetRawValue());
                if (areaLevel != spawnAreaLevels.end() && !IsAreaLevelAllowed(bot, areaLevel->second))
                    continue;
            }

            nearestDist = dist;
            nearest = &pos;
        }
    }

    return nearest;
}

QuestSpawnChoice TravelMgr::SelectQuestObjectiveSpawn(Player* bot, uint32 questId,
                                                      std::unordered_set<uint64> const& triedSpawns, bool ordered) const
{
    QuestSpawnChoice choice;
    Quest const* quest = sObjectMgr->GetQuestTemplate(questId);
    auto const& statusMap = bot->getQuestStatusMap();
    auto const statusItr = statusMap.find(questId);
    if (!quest || statusItr == statusMap.end())
        return choice;

    QuestStatusData const& status = statusItr->second;
    float nearestDist = ordered ? FLT_MAX : GetQuestTravelRange(bot);

    for (int32 idx = 0; idx < QUEST_OBJECTIVES_COUNT + QUEST_ITEM_OBJECTIVES_COUNT; ++idx)
    {
        if (idx < QUEST_OBJECTIVES_COUNT)
        {
            if (!quest->RequiredNpcOrGo[idx] || status.CreatureOrGOCount[idx] >= quest->RequiredNpcOrGoCount[idx])
                continue;
        }
        else
        {
            int32 const item = idx - QUEST_OBJECTIVES_COUNT;
            if (!quest->RequiredItemId[item] || !quest->RequiredItemCount[item] ||
                status.ItemCount[item] >= quest->RequiredItemCount[item])
                continue;
        }

        if (GuidPosition const* spawn =
                FindNearestSpawn(bot, GetQuestObjectiveEntries(questId, 1u << idx), triedSpawns, ordered, nearestDist))
        {
            choice.spawn = spawn;
            choice.objectiveIdx = idx;
        }
    }

    return choice;
}

GuidPosition const* TravelMgr::SelectQuestEnderSpawn(Player* bot, uint32 questId,
                                                     std::unordered_set<uint64> const& triedSpawns, bool ordered) const
{
    float nearestDist = ordered ? FLT_MAX : GetQuestTravelRange(bot);
    return FindNearestSpawn(bot, GetQuestEnderEntries(questId), triedSpawns, ordered, nearestDist);
}
