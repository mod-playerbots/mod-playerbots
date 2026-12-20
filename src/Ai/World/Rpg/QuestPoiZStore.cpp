/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "QuestPoiZStore.h"

#include "DatabaseEnv.h"
#include "GridDefines.h"
#include "PlayerbotsDatabase.h"
#include "QueryResult.h"
#include "Log.h"
#include <algorithm>
#include <cfloat>
#include <cstdio>

QuestPoiZStore& QuestPoiZStore::Instance()
{
    static QuestPoiZStore instance;
    return instance;
}

void QuestPoiZStore::Load()
{
    _candidates.clear();

    // The table is optional: a server with Playerbots.Updates.EnableDatabases=0 may not have it.
    // Check for the new XYZ/ObjectiveIndex columns first; the core's MySQL connection treats
    // ER_NO_SUCH_TABLE / unknown column as fatal, so a SELECT on a legacy/missing table would
    // abort worldserver before the fallback.
    PreparedQueryResult table = PlayerbotsDatabase.Query(
        PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_QUEST_POI_Z_TABLE));
    Field* check = table ? table->Fetch() : nullptr;
    if (!check || check[0].Get<uint64_t>() < 3)
    {
        LOG_INFO("playerbots",
                 "Quest POI Z store: playerbots_quest_poi_z (XYZ schema) is not present; "
                 "quest destinations use the terrain-height fallback.");
        return;
    }

    // A direct startup query also avoids Field::GetData()'s unaligned raw-pointer read for the
    // packed prepared row.
    QueryResult result = PlayerbotsDatabase.Query(
        "SELECT `QuestId`, `PoiIdx`, `ObjectiveIndex`, `PointIdx`, `Rank`, `MapId`, "
        "`X`, `Y`, `Z`, `Confidence`, `NavmeshOk`, `Evidence`, `WalkablePoints` "
        "FROM `playerbots_quest_poi_z` WHERE `X` IS NOT NULL AND `Y` IS NOT NULL "
        "ORDER BY `QuestId`, `PoiIdx`, `ObjectiveIndex`, `Rank`, `Confidence` DESC, "
        "`PointIdx`, `Z`");

    if (!result)
    {
        LOG_INFO("playerbots",
                 "Quest POI Z store: no baked XYZ rows (playerbots_quest_poi_z empty); "
                 "quest destinations use the terrain-height fallback.");
        return;
    }

    uint32 rows = 0;
    uint32 syntheticRows = 0;
    uint32 triggerRows = 0;
    uint32 walkableRows = 0;
    do
    {
        Field* fields = result->Fetch();

        QuestPoiZCandidate candidate;
        candidate.objectiveIndex = fields[2].Get<int16>();
        candidate.pointIdx = fields[3].Get<uint16>();
        candidate.rank = fields[4].Get<uint16>();
        candidate.mapId = fields[5].Get<uint16>();
        candidate.x = fields[6].Get<float>();
        candidate.y = fields[7].Get<float>();
        candidate.z = fields[8].Get<float>();
        candidate.confidence = fields[9].Get<uint8>();
        candidate.navmeshOk = fields[10].Get<uint8>() != 0;
        candidate.evidence = fields[11].Get<std::string>();

        if (!Acore::IsValidMapCoord(candidate.x, candidate.y, candidate.z))
            continue;

        if (!fields[12].IsNull())
        {
            std::string const& walkable = fields[12].Get<std::string>();
            size_t start = 0;
            while (start < walkable.size())
            {
                size_t const end = walkable.find(';', start);
                std::string const token =
                    walkable.substr(start, end == std::string::npos ? std::string::npos : end - start);

                float x = 0.0f, y = 0.0f, z = 0.0f;
                if (sscanf(token.c_str(), "%f,%f,%f", &x, &y, &z) == 3 && Acore::IsValidMapCoord(x, y, z))
                    candidate.walkablePoints.push_back({x, y, z});

                if (end == std::string::npos)
                    break;
                start = end + 1;
            }
        }

        if (candidate.evidence.find("trigger") != std::string::npos)
            ++triggerRows;
        if (!candidate.walkablePoints.empty())
            ++walkableRows;
        if (fields[1].Get<uint16>() == 65535)
            ++syntheticRows;

        _candidates[Key(fields[0].Get<uint32>(), fields[1].Get<uint16>(), candidate.objectiveIndex)]
            .push_back(candidate);
        ++rows;
    } while (result->NextRow());

    // Sort by rank, then confidence; tied rows stay deterministically ordered.
    for (auto& [key, list] : _candidates)
        std::stable_sort(list.begin(), list.end(), [](QuestPoiZCandidate const& a, QuestPoiZCandidate const& b)
        {
            if (a.rank != b.rank)
                return a.rank < b.rank;
            if (a.confidence != b.confidence)
                return a.confidence > b.confidence;
            if (a.mapId != b.mapId)
                return a.mapId < b.mapId;
            if (a.x != b.x)
                return a.x < b.x;
            if (a.y != b.y)
                return a.y < b.y;
            return a.z < b.z;
        });

    LOG_INFO("playerbots",
             "Quest POI Z store: loaded {} XYZ candidates for {} quest POI/objective keys "
             "({} synthetic objective rows, {} trigger evidence, {} with walkable points).",
             rows, _candidates.size(), syntheticRows, triggerRows, walkableRows);
}

std::vector<QuestPoiZCandidate const*> QuestPoiZStore::LookupAll(uint32 questId, uint32 poiId,
                                                                 int32 objectiveIndex) const
{
    std::vector<QuestPoiZCandidate const*> result;

    auto itr = _candidates.find(Key(questId, poiId, objectiveIndex));
    if (itr == _candidates.end())
        return result;

    for (QuestPoiZCandidate const& candidate : itr->second)
        if (candidate.navmeshOk)
            result.push_back(&candidate);

    return result;
}

QuestPoiZCandidate const* QuestPoiZStore::Lookup(uint32 questId, uint32 poiId, int32 objectiveIndex) const
{
    std::vector<QuestPoiZCandidate const*> const candidates = LookupAll(questId, poiId, objectiveIndex);
    return candidates.empty() ? nullptr : candidates.front();
}

bool QuestPoiZStore::FindNearestWalkablePoint(uint32 questId, uint32 poiId, int32 objectiveIndex,
                                              uint32 mapId, float x, float y,
                                              float& outX, float& outY, float& outZ,
                                              std::function<bool(float, float, float)> const& accept) const
{
    auto itr = _candidates.find(Key(questId, poiId, objectiveIndex));
    if (itr == _candidates.end())
        return false;

    bool found = false;
    float bestDistance = FLT_MAX;
    for (QuestPoiZCandidate const& candidate : itr->second)
    {
        if (candidate.mapId != mapId || !candidate.navmeshOk)
            continue;

        auto consider = [&](float px, float py, float pz)
        {
            if (accept && !accept(px, py, pz))
                return;
            float const dx = px - x;
            float const dy = py - y;
            float const dist = dx * dx + dy * dy;
            if (dist < bestDistance)
            {
                bestDistance = dist;
                outX = px;
                outY = py;
                outZ = pz;
                found = true;
            }
        };

        consider(candidate.x, candidate.y, candidate.z);
        for (std::array<float, 3> const& point : candidate.walkablePoints)
            consider(point[0], point[1], point[2]);
    }

    return found;
}
