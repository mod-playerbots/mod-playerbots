/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_QUESTPOIZSTORE_H
#define PLAYERBOTS_QUESTPOIZSTORE_H

#include "Define.h"
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

// One baked walkable destination candidate for a quest POI or an objective slot
// (synthetic PoiIdx = 65535). Coordinates are the final navmesh-validated point;
// the runtime no longer pairs the baked Z with quest_poi_points XY.
struct QuestPoiZCandidate
{
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
    uint16 pointIdx{0};       // legacy/diagnostic (0 for XYZ rows)
    int32 objectiveIndex{-1}; // quest_poi.ObjectiveIndex or objective slot
    uint32 mapId{0};
    uint16 rank{1};
    uint8 confidence{0};
    bool navmeshOk{true};
    std::string evidence;
    std::vector<std::array<float, 3>> walkablePoints;
};

// Baked walkable destinations for quest POIs (`playerbots_quest_poi_z`), generated offline by
// apps/quest_poi_z_baker/quest_poi_z_baker.py. Loaded once at startup on the world thread; read-only
// afterwards. Absent table/rows or legacy rows without X/Y = destinations keep using the
// terrain-height fallback.
class QuestPoiZStore
{
public:
    static QuestPoiZStore& Instance();

    void Load();

    // All ranked candidates for (questId, poiId, objectiveIndex), best first (all maps).
    // Synthetic objective rows use poiId = 65535 and the objective slot index.
    std::vector<QuestPoiZCandidate const*> LookupAll(uint32 questId, uint32 poiId, int32 objectiveIndex) const;

    QuestPoiZCandidate const* Lookup(uint32 questId, uint32 poiId, int32 objectiveIndex) const;

    // Walkable sample nearest (x,y) for a quest POI on mapId, used to approach an area trigger
    // whose center sits outside the POI outline. `accept` filters samples by the trigger volume
    // before the nearest-point test. Returns false when the POI has no accepted baked samples.
    bool FindNearestWalkablePoint(uint32 questId, uint32 poiId, int32 objectiveIndex, uint32 mapId,
                                  float x, float y, float& outX, float& outY, float& outZ,
                                  std::function<bool(float, float, float)> const& accept = {}) const;

private:
    static uint64_t Key(uint32 questId, uint32 poiId, int32 objectiveIndex)
    {
        return (uint64_t(questId) << 32) | (uint64_t(uint16_t(poiId)) << 16) |
               uint64_t(uint16_t(int16_t(objectiveIndex)));
    }

    std::unordered_map<uint64_t, std::vector<QuestPoiZCandidate>> _candidates;
};

#endif
