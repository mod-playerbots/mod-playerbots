/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "QuestPoiZGeometryWorker.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iomanip>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <vector>

#include "DatabaseEnv.h"
#include "DetourExtended.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshQuery.h"
#include "IVMapMgr.h"
#include "Log.h"
#include "Map.h"
#include "MapCollisionData.h"
#include "MapDefines.h"
#include "PlayerbotOperation.h"
#include "PlayerbotWorldThreadProcessor.h"
#include "PlayerbotsDatabase.h"
#include "TravelMgr.h"

namespace
{
constexpr float INVALID_HEIGHT_LIMIT = -100000.0f;
constexpr float AIR_MARGIN = 0.25f;
constexpr float AIR_CEILING_CLEARANCE = 2.5f;
constexpr float WALL_CLEARANCE = 0.5f;
constexpr float FALLBACK_WMO_SEARCH = 200.0f;
constexpr float MAX_REF_DISTANCE = 5000.0f;
constexpr float COLLISION_HEIGHT = 2.03128f;
constexpr float MOUNTED_CEILING_SEARCH = 400.0f;
constexpr float SWIM_SURFACE_SLACK = 0.5f;
constexpr float SWIM_SURFACE_TOLERANCE = 2.5f;
constexpr float LIQUID_SURFACE_OFFSET = 0.1f;
constexpr size_t MAX_WMO_HITS = 6;
constexpr uint32 FILE_POLL_MS = 20;
constexpr int DETOUR_NODE_POOL = 40000;
constexpr int DETOUR_MAX_POLYS = 1024;

struct Point3
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct ValidPoint
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float headroom = 0.0f;
};

struct SnapResult
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float headroom = 0.0f;
    float d3 = 0.0f;
    float dz = 0.0f;
};

struct TravelNode
{
    uint32 id = 0;
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    bool outdoor = false;
};

struct TravelNodeRef
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    std::string label;
};

class GeometryBatchOperation : public PlayerbotOperation
{
public:
    explicit GeometryBatchOperation(std::function<void()> fn) : _fn(std::move(fn)) {}

    bool Execute() override
    {
        if (_fn)
            _fn();

        return true;
    }

    std::string GetName() const override { return "QuestPoiZGeometryBatch"; }

private:
    std::function<void()> _fn;
};

std::string ReadTextFile(std::filesystem::path const& path)
{
    std::ifstream in(path, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool WriteTextFileAtomic(std::filesystem::path const& path, std::string const& text)
{
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out)
            return false;

        out << text;
        if (!out)
            return false;
    }

    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    return !ec;
}

float Dist2D(float ax, float ay, float bx, float by) { return std::hypot(ax - bx, ay - by); }

float Dist3D(Point3 const& a, Point3 const& b)
{
    return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
}
}  // namespace

struct QuestPoiZGeometryWorker::Impl
{
    uint32 mapId = 0;
    Map* map = nullptr;
    Unit* unit = nullptr;
    dtNavMesh const* navMesh = nullptr;
    dtNavMeshQuery* detourQuery = nullptr;

    bool nodesLoaded = false;
    std::unordered_map<uint32, std::vector<TravelNode>> nodesByMap;
    std::unordered_map<uint32, bool> hasOutdoorNodes;

    std::thread workerThread;
    std::atomic<bool> running{false};
    std::string workerDir;
    std::mutex batchMutex;
    std::shared_ptr<std::atomic<bool>> currentBatchCancel;

    ~Impl()
    {
        running = false;
        CancelBatch();
        if (workerThread.joinable())
            workerThread.join();
    }

    std::shared_ptr<std::atomic<bool>> StartBatchCancel()
    {
        auto cancel = std::make_shared<std::atomic<bool>>(false);
        std::lock_guard<std::mutex> lock(batchMutex);
        currentBatchCancel = cancel;
        return cancel;
    }

    void CancelBatch()
    {
        std::shared_ptr<std::atomic<bool>> cancel;
        {
            std::lock_guard<std::mutex> lock(batchMutex);
            cancel = currentBatchCancel;
            currentBatchCancel.reset();
        }

        if (cancel)
            cancel->store(true);
    }

    void ReleaseMap()
    {
        if (detourQuery)
        {
            dtFreeNavMeshQuery(detourQuery);
            detourQuery = nullptr;
        }

        navMesh = nullptr;
        map = nullptr;
        unit = nullptr;
        mapId = 0;
        TravelMgr::instance().ReleasePathingCreatures();
    }

    bool EnsureMap(uint32 newMapId)
    {
        if (map && mapId == newMapId && unit)
            return true;

        ReleaseMap();
        unit = TravelMgr::instance().GetPathingCreature(newMapId);
        if (!unit || !unit->GetMap())
        {
            ReleaseMap();
            return false;
        }

        map = unit->GetMap();
        mapId = newMapId;
        navMesh = map->GetMapCollisionData().GetMMapData().GetNavMesh();
        if (navMesh)
        {
            detourQuery = dtAllocNavMeshQuery();
            if (!detourQuery || dtStatusFailed(detourQuery->init(navMesh, DETOUR_NODE_POOL)))
            {
                if (detourQuery)
                    dtFreeNavMeshQuery(detourQuery);

                detourQuery = nullptr;
            }
        }

        return true;
    }

    float GridHeight(float x, float y) const { return map ? map->GetGridHeight(x, y) : INVALID_HEIGHT_LIMIT - 1.0f; }

    float Height(float x, float y, float z, float search = 50.0f, bool vmap = true) const
    {
        return map ? map->GetHeight(x, y, z, vmap, search) : INVALID_HEIGHT_LIMIT - 1.0f;
    }

    bool IsRegularOutdoor(float x, float y, float z) const
    {
        float gh = GridHeight(x, y);
        return gh > INVALID_HEIGHT_LIMIT && z >= gh - 8.0f;
    }

    float CeilingZ(float x, float y, float z) const
    {
        float offset = 2.0f;
        while (offset <= 300.0f)
        {
            float hit = Height(x, y, z + offset, MOUNTED_CEILING_SEARCH, true);
            if (hit > z + AIR_MARGIN)
                return hit;

            offset *= 2.0f;
        }

        return std::numeric_limits<float>::infinity();
    }

    bool WallClear(float x, float y, float z) const
    {
        if (!map)
            return false;

        auto const& staticTree = map->GetMapCollisionData().GetStaticTree();
        static constexpr float DIRS[4][2] = {{1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}};
        for (auto const& dir : DIRS)
        {
            float rx = 0.0f, ry = 0.0f, rz = 0.0f;
            if (staticTree.GetObjectHitPos(x, y, z, x + dir[0] * WALL_CLEARANCE, y + dir[1] * WALL_CLEARANCE, z, rx, ry,
                                           rz, 0.0f))
                return false;
        }

        return true;
    }

    bool AirValid(float x, float y, float z) const
    {
        float floor = Height(x, y, z, MOUNTED_CEILING_SEARCH, true);
        if (floor <= INVALID_HEIGHT_LIMIT)
            return false;

        float ceiling = CeilingZ(x, y, z);
        if (z - floor < AIR_MARGIN || ceiling - z < AIR_CEILING_CLEARANCE)
            return false;

        if (!WallClear(x, y, z))
            return false;

        float gh = GridHeight(x, y);
        if (gh > INVALID_HEIGHT_LIMIT && z < gh - AIR_CEILING_CLEARANCE)
            return ceiling <= z + 300.0f;

        return true;
    }

    bool SwimValid(float x, float y, float z) const
    {
        if (!map)
            return false;

        LiquidData liq = map->GetLiquidData(PHASEMASK_NORMAL, x, y, z, COLLISION_HEIGHT, {});
        if (!(liq.Status & MAP_LIQUID_STATUS_SWIMMING) || liq.Level <= INVALID_HEIGHT_LIMIT)
            return false;

        float floor = Height(x, y, z, MOUNTED_CEILING_SEARCH, true);
        if (floor <= INVALID_HEIGHT_LIMIT)
            return false;

        if (!WallClear(x, y, z))
            return false;

        float gh = GridHeight(x, y);
        if (gh > INVALID_HEIGHT_LIMIT && z < gh - AIR_CEILING_CLEARANCE)
        {
            float ceiling = CeilingZ(x, y, z);
            if (ceiling > z + 300.0f)
                return false;
        }

        if (z > liq.Level + SWIM_SURFACE_SLACK)
            return false;

        return z - floor >= AIR_MARGIN;
    }

    std::optional<ValidPoint> ValidatePoint(float x, float y, float z) const
    {
        float floor = Height(x, y, z + 3.0f, 50.0f, true);
        if (floor > INVALID_HEIGHT_LIMIT && std::fabs(floor - z) <= 4.0f)
        {
            float const fz = floor + 0.6f;
            if (AirValid(x, y, fz))
            {
                float const ceiling = CeilingZ(x, y, fz);
                float const headroom = std::isfinite(ceiling) ? ceiling - floor : 50.0f;
                if (headroom >= AIR_CEILING_CLEARANCE)
                    return ValidPoint{x, y, floor, headroom};
            }
        }

        if (map)
        {
            LiquidData liq = map->GetLiquidData(PHASEMASK_NORMAL, x, y, z, COLLISION_HEIGHT, {});
            if (liq.Level > INVALID_HEIGHT_LIMIT && std::fabs(z - liq.Level) <= SWIM_SURFACE_TOLERANCE)
            {
                float const pz = std::min(z, liq.Level - LIQUID_SURFACE_OFFSET);
                if (SwimValid(x, y, pz))
                    return ValidPoint{x, y, pz, 10.0f};
            }
        }

        return std::nullopt;
    }

    std::optional<float> VmapFloorNear(float x, float y, float z, float tol = 4.0f) const
    {
        if (!map)
            return std::nullopt;

        VMAP::AreaAndLiquidData data;
        if (!map->GetMapCollisionData().GetStaticTree().GetAreaAndLiquidData(x, y, z + std::min(tol, 3.0f), {}, data))
            return std::nullopt;

        float const floor = data.floorZ;
        if (floor <= INVALID_HEIGHT_LIMIT || std::fabs(floor - z) > tol)
            return std::nullopt;

        return floor;
    }

    std::vector<float> WmoHeightsAbove(float x, float y, float z) const
    {
        std::vector<float> hits;
        if (!map)
            return hits;

        auto const& staticTree = map->GetMapCollisionData().GetStaticTree();
        float queryZ = z + FALLBACK_WMO_SEARCH;
        for (size_t i = 0; i < MAX_WMO_HITS; ++i)
        {
            float const hit = staticTree.getHeight(x, y, queryZ, FALLBACK_WMO_SEARCH + 5.0f);
            if (hit <= INVALID_HEIGHT_LIMIT || hit <= z + 4.0f)
                break;

            hits.push_back(hit);
            queryZ = hit - 0.5f;
        }

        return hits;
    }

    bool FindNearestPoly(float px, float py, float pz, float ex, float ey, float ez, float& wx, float& wy,
                         float& wz) const
    {
        if (!map)
            return false;

        dtNavMeshQuery const* query = map->GetMapCollisionData().GetMMapData().GetNavMeshQuery();
        if (!query)
            return false;

        dtQueryFilter filter;
        filter.setIncludeFlags(NAV_GROUND | NAV_WATER);
        filter.setExcludeFlags(NAV_MAGMA | NAV_SLIME | NAV_GROUND_STEEP);

        float const point[3] = {py, pz, px};
        float const extents[3] = {ex, ey, ez};
        float closest[3] = {0.0f, 0.0f, 0.0f};
        dtPolyRef polyRef = 0;
        if (dtStatusFailed(query->findNearestPoly(point, extents, &filter, &polyRef, closest)) || !polyRef)
            return false;

        wx = closest[2];
        wy = closest[0];
        wz = closest[1];
        return true;
    }

    std::optional<SnapResult> SnapToNavmesh(float tx, float ty, float tz) const
    {
        static constexpr float EXTS[4][3] = {
            {5.0f, 8.0f, 5.0f}, {10.0f, 12.0f, 10.0f}, {20.0f, 15.0f, 20.0f}, {35.0f, 20.0f, 35.0f}};

        std::optional<SnapResult> best;
        for (auto const& ext : EXTS)
        {
            float wx = 0.0f, wy = 0.0f, wz = 0.0f;
            if (!FindNearestPoly(tx, ty, tz, ext[0], ext[1], ext[2], wx, wy, wz))
                continue;

            if (Dist2D(wx, wy, tx, ty) > ext[0] + 1.0f)
                continue;

            auto val = ValidatePoint(wx, wy, wz);
            if (!val)
                continue;

            SnapResult const cand{val->x,
                                  val->y,
                                  val->z,
                                  val->headroom,
                                  Dist3D(Point3{val->x, val->y, val->z}, Point3{tx, ty, tz}),
                                  std::fabs(val->z - tz)};
            if (!best || cand.d3 < best->d3)
                best = cand;

            if (cand.d3 <= 4.0f)
                break;
        }

        return best;
    }

    bool HasWmoContext(float px, float py, float base, std::vector<float> const& hits) const
    {
        if (!hits.empty())
            return true;

        for (float radius : {8.0f, 16.0f})
        {
            for (int i = 0; i < 8; ++i)
            {
                float const angle = i * static_cast<float>(M_PI) / 4.0f;
                float const hx = px + std::cos(angle) * radius;
                float const hy = py + std::sin(angle) * radius;
                if (!WmoHeightsAbove(hx, hy, base).empty())
                    return true;
            }
        }

        return false;
    }

    std::optional<ValidPoint> SnapFallbackPoint(float px, float py) const
    {
        float const gh = GridHeight(px, py);
        std::optional<float> prefZ;
        if (gh > INVALID_HEIGHT_LIMIT)
            prefZ = gh;
        else
        {
            float const h = Height(px, py, 2000.0f, 4000.0f, true);
            if (h > INVALID_HEIGHT_LIMIT)
                prefZ = h;
        }

        float const base = prefZ.value_or(0.0f);
        std::vector<float> wmoHits;
        if (prefZ)
            wmoHits = WmoHeightsAbove(px, py, base);
        bool const wmoContext = prefZ && HasWmoContext(px, py, base, wmoHits);

        static constexpr float EXTS[3][3] = {{8.0f, 20.0f, 8.0f}, {18.0f, 45.0f, 18.0f}, {35.0f, 120.0f, 35.0f}};

        if (wmoContext)
        {
            std::vector<float> guesses;
            for (float h : wmoHits)
                guesses.insert(guesses.end(), {h, h - 2.0f, h + 1.0f});
            for (float off : {10.0f, 20.0f, 30.0f, 45.0f, 60.0f, 90.0f, 130.0f, 180.0f, 240.0f, 320.0f})
                guesses.push_back(base + off);
            for (float off : {0.0f, -10.0f, -40.0f, -100.0f, -200.0f, -350.0f})
                guesses.push_back(base + off);
            guesses.push_back(0.0f);
            guesses.push_back(500.0f);

            std::sort(guesses.begin(), guesses.end(),
                      [base](float a, float b) { return std::fabs(a - base) < std::fabs(b - base); });

            float lastZ = std::numeric_limits<float>::quiet_NaN();
            for (float zc : guesses)
            {
                if (std::isfinite(lastZ) && std::fabs(zc - lastZ) < 0.05f)
                    continue;

                lastZ = zc;
                for (auto const& ext : EXTS)
                {
                    float wx = 0.0f, wy = 0.0f, wz = 0.0f;
                    if (!FindNearestPoly(px, py, zc, ext[0], ext[1], ext[2], wx, wy, wz))
                        continue;

                    auto val = ValidatePoint(wx, wy, wz);
                    if (!val)
                        continue;

                    if (std::fabs(val->x - px) > 80.0f || std::fabs(val->y - py) > 80.0f)
                        continue;

                    if (!VmapFloorNear(val->x, val->y, val->z))
                        break;

                    return *val;
                }
            }

            return std::nullopt;
        }

        std::vector<float> guesses;
        for (float off : {0.0f, -10.0f, -40.0f, -100.0f, -200.0f, -350.0f})
            guesses.push_back(base + off);
        if (prefZ)
        {
            guesses.push_back(0.0f);
            guesses.push_back(500.0f);
        }

        std::optional<ValidPoint> best;
        float bestPen = 0.0f;
        float bestHd = 0.0f;
        bool haveBest = false;
        for (float zc : guesses)
        {
            for (auto const& ext : EXTS)
            {
                float wx = 0.0f, wy = 0.0f, wz = 0.0f;
                if (!FindNearestPoly(px, py, zc, ext[0], ext[1], ext[2], wx, wy, wz))
                    continue;

                auto val = ValidatePoint(wx, wy, wz);
                if (!val)
                    continue;

                if (std::fabs(val->x - px) > 80.0f || std::fabs(val->y - py) > 80.0f)
                    continue;

                float const hd = Dist2D(val->x, val->y, px, py);
                float const pen = prefZ ? std::fabs(val->z - *prefZ) : 0.0f;
                if (!haveBest || pen < bestPen || (pen == bestPen && hd < bestHd))
                {
                    best = *val;
                    bestPen = pen;
                    bestHd = hd;
                    haveBest = true;
                }

                if (prefZ && pen <= 8.0f && hd <= 6.0f)
                    return best;

                break;
            }
        }

        return best;
    }

    bool IsSwimPoint(float x, float y, float z) const
    {
        if (!map)
            return false;

        LiquidData liq = map->GetLiquidData(PHASEMASK_NORMAL, x, y, z, COLLISION_HEIGHT, {});
        if (liq.Level <= INVALID_HEIGHT_LIMIT || std::fabs(z - liq.Level) > SWIM_SURFACE_TOLERANCE)
            return false;

        float const pz = std::min(z, liq.Level - LIQUID_SURFACE_OFFSET);
        return SwimValid(x, y, pz);
    }

    bool ProbePath(float ax, float ay, float az, float bx, float by, float bz)
    {
        if (!detourQuery || !navMesh)
            return false;

        dtQueryFilterExt filter;
        filter.setIncludeFlags(NAV_GROUND | NAV_WATER);
        filter.setExcludeFlags(NAV_MAGMA | NAV_SLIME | NAV_GROUND_STEEP);
        filter.setAreaCost(NAV_WATER, 20.0f);

        auto getPoly = [&](float x, float y, float z) -> dtPolyRef
        {
            float const point[3] = {y, z, x};
            static constexpr float EXTS[2][3] = {{3.0f, 5.0f, 3.0f}, {3.0f, 50.0f, 3.0f}};
            for (auto const& ext : EXTS)
            {
                dtPolyRef polyRef = 0;
                float closest[3] = {0.0f, 0.0f, 0.0f};
                if (dtStatusSucceed(detourQuery->findNearestPoly(point, ext, &filter, &polyRef, closest)) && polyRef)
                    return polyRef;
            }

            return 0;
        };

        dtPolyRef const startRef = getPoly(ax, ay, az);
        dtPolyRef const endRef = getPoly(bx, by, bz);
        if (!startRef || !endRef)
            return false;

        float const startPoint[3] = {ay, az, ax};
        float const endPoint[3] = {by, bz, bx};
        dtPolyRef polys[DETOUR_MAX_POLYS];
        int polyCount = 0;
        dtStatus const status =
            detourQuery->findPath(startRef, endRef, startPoint, endPoint, &filter, polys, &polyCount, DETOUR_MAX_POLYS);
        if (dtStatusFailed(status) || polyCount <= 0)
            return false;

        bool const partial = dtStatusDetail(status, DT_PARTIAL_RESULT) || polys[polyCount - 1] != endRef;
        if (partial)
        {
            if (!IsSwimPoint(bx, by, bz))
                return false;

            float closest[3] = {0.0f, 0.0f, 0.0f};
            if (dtStatusFailed(detourQuery->closestPointOnPoly(polys[polyCount - 1], endPoint, closest, nullptr)))
                return false;

            return Dist2D(closest[2], closest[0], bx, by) <= 8.0f && std::fabs(closest[1] - bz) <= 6.0f;
        }

        float closestEnd[3] = {0.0f, 0.0f, 0.0f};
        if (dtStatusFailed(detourQuery->closestPointOnPoly(endRef, endPoint, closestEnd, nullptr)))
            return false;

        return Dist2D(closestEnd[2], closestEnd[0], bx, by) <= 3.0f && std::fabs(closestEnd[1] - bz) <= 6.0f;
    }

    void LoadNodes()
    {
        if (nodesLoaded)
            return;

        nodesLoaded = true;
        if (PreparedQueryResult result =
                PlayerbotsDatabase.Query(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_TRAVELNODE)))
        {
            do
            {
                Field* fields = result->Fetch();
                uint32 const id = fields[0].Get<uint32>();
                uint32 const nodeMap = fields[2].Get<uint32>();
                float const x = fields[3].Get<float>();
                float const y = fields[4].Get<float>();
                float const z = fields[5].Get<float>();
                nodesByMap[nodeMap].push_back(TravelNode{id, x, y, z, false});
            } while (result->NextRow());
        }
    }

    std::vector<TravelNode> const& NodesForMap(uint32 checkMapId)
    {
        LoadNodes();
        auto& nodes = nodesByMap[checkMapId];
        auto it = hasOutdoorNodes.find(checkMapId);
        if (it == hasOutdoorNodes.end())
        {
            bool anyOutdoor = false;
            for (auto& n : nodes)
            {
                n.outdoor = IsRegularOutdoor(n.x, n.y, n.z);
                anyOutdoor = anyOutdoor || n.outdoor;
            }

            hasOutdoorNodes[checkMapId] = anyOutdoor;
        }

        return nodes;
    }

    std::vector<TravelNodeRef> NearestNodes(float x, float y, float z, int k, bool outdoorOnly)
    {
        std::vector<TravelNode> const& nodes = NodesForMap(mapId);
        std::vector<std::pair<float, TravelNode const*>> found;
        for (auto const& n : nodes)
        {
            if (outdoorOnly && !n.outdoor)
                continue;

            float const d = std::sqrt((n.x - x) * (n.x - x) + (n.y - y) * (n.y - y) + (n.z - z) * (n.z - z));
            found.emplace_back(d, &n);
        }

        size_t const count = std::min<size_t>(static_cast<size_t>(std::max(0, k)), found.size());
        std::partial_sort(found.begin(), found.begin() + count, found.end(),
                          [](auto const& a, auto const& b) { return a.first < b.first; });

        std::vector<TravelNodeRef> refs;
        for (size_t i = 0; i < count; ++i)
        {
            auto const* n = found[i].second;
            refs.push_back(TravelNodeRef{n->x, n->y, n->z, "travel:" + std::to_string(n->id)});
        }

        return refs;
    }

    std::vector<TravelNodeRef> TerrainRefCandidates(float x, float y, float /*z*/, int maxRefs) const
    {
        std::vector<TravelNodeRef> refs;
        static constexpr float RADII[5] = {25.0f, 50.0f, 100.0f, 200.0f, 400.0f};
        for (float radius : RADII)
        {
            for (int i = 0; i < 8; ++i)
            {
                float const angle = i * static_cast<float>(M_PI) / 4.0f;
                float const sx = x + std::cos(angle) * radius;
                float const sy = y + std::sin(angle) * radius;
                float const gh = GridHeight(sx, sy);
                if (gh <= INVALID_HEIGHT_LIMIT)
                    continue;

                refs.push_back(TravelNodeRef{sx, sy, gh, "terrain"});
                if (static_cast<int>(refs.size()) >= maxRefs)
                    return refs;
            }
        }

        return refs;
    }

    bool Reachable(float x, float y, float z, std::string& label)
    {
        if (!map || !detourQuery)
        {
            label = "no-map";
            return false;
        }

        bool const outdoorSelf = IsRegularOutdoor(x, y, z);
        NodesForMap(mapId);
        std::vector<TravelNodeRef> refs;
        if (outdoorSelf)
        {
            auto terrain = TerrainRefCandidates(x, y, z, 2);
            for (auto& r : terrain)
            {
                r.label = "terrain-near";
                refs.push_back(r);
            }

            if (hasOutdoorNodes[mapId])
            {
                for (auto& r : NearestNodes(x, y, z, 3, true))
                {
                    r.label = "travel-outdoor:" + r.label.substr(7);
                    refs.push_back(r);
                }
            }
        }
        else
        {
            auto anyNodes = NearestNodes(x, y, z, 6, false);
            std::vector<TravelNode> const& nodes = NodesForMap(mapId);
            for (auto const& r : anyNodes)
            {
                bool outdoor = false;
                for (auto const& n : nodes)
                    if (std::fabs(n.x - r.x) < 0.01f && std::fabs(n.y - r.y) < 0.01f && std::fabs(n.z - r.z) < 0.01f)
                    {
                        outdoor = n.outdoor;
                        break;
                    }

                if (!outdoor)
                    refs.push_back(r);
            }

            if (hasOutdoorNodes[mapId])
            {
                for (auto& r : NearestNodes(x, y, z, 4, true))
                {
                    r.label = "travel-outdoor:" + r.label.substr(7);
                    refs.push_back(r);
                }
            }

            for (auto& r : TerrainRefCandidates(x, y, z, 3))
                refs.push_back(r);

            for (auto const& r : anyNodes)
            {
                bool outdoor = false;
                for (auto const& n : nodes)
                    if (std::fabs(n.x - r.x) < 0.01f && std::fabs(n.y - r.y) < 0.01f && std::fabs(n.z - r.z) < 0.01f)
                    {
                        outdoor = n.outdoor;
                        break;
                    }

                if (outdoor)
                    refs.push_back(r);
            }
        }

        struct SeenKey
        {
            int x, y, z;
            std::string label;
            bool operator==(SeenKey const& o) const { return x == o.x && y == o.y && z == o.z && label == o.label; }
        };
        std::vector<SeenKey> seen;
        for (auto const& ref : refs)
        {
            SeenKey key{static_cast<int>(std::lround(ref.x * 10.0f)), static_cast<int>(std::lround(ref.y * 10.0f)),
                        static_cast<int>(std::lround(ref.z * 10.0f)), ref.label};
            if (std::find(seen.begin(), seen.end(), key) != seen.end())
                continue;

            seen.push_back(key);
            float const dx = ref.x - x, dy = ref.y - y, dz = ref.z - z;
            if (dx * dx + dy * dy + dz * dz > MAX_REF_DISTANCE * MAX_REF_DISTANCE)
                continue;

            if (ProbePath(ref.x, ref.y, ref.z, x, y, z))
            {
                label = ref.label;
                return true;
            }
        }

        label = "unreachable";
        return false;
    }

    std::string ProcessRequest(std::string const& requestText)
    {
        std::istringstream input(requestText);
        std::ostringstream out;
        out << std::fixed << std::setprecision(2);

        std::string line;
        while (std::getline(input, line))
        {
            std::istringstream ls(line);
            std::string cmd;
            if (!(ls >> cmd) || cmd.empty() || cmd[0] == '#')
                continue;

            if (cmd == "MAP")
            {
                uint32 newMap = 0;
                if (ls >> newMap)
                    EnsureMap(newMap);
            }
            else if (cmd == "RELEASE")
            {
                ReleaseMap();
            }
            else if (cmd == "SNAP")
            {
                float x = 0.0f, y = 0.0f, z = 0.0f;
                if (!(ls >> x >> y >> z) || !map)
                {
                    out << "NO\n";
                    continue;
                }

                auto res = SnapToNavmesh(x, y, z);
                if (!res)
                    out << "NO\n";
                else
                    out << "OK " << res->x << ' ' << res->y << ' ' << res->z << ' ' << res->headroom << ' ' << res->d3
                        << ' ' << res->dz << '\n';
            }
            else if (cmd == "VALIDATE")
            {
                float x = 0.0f, y = 0.0f, z = 0.0f;
                if (!(ls >> x >> y >> z) || !map)
                {
                    out << "NO\n";
                    continue;
                }

                auto val = ValidatePoint(x, y, z);
                if (!val)
                    out << "NO\n";
                else
                    out << "OK " << val->x << ' ' << val->y << ' ' << val->z << ' ' << val->headroom << '\n';
            }
            else if (cmd == "FALLBACK")
            {
                float x = 0.0f, y = 0.0f;
                if (!(ls >> x >> y) || !map)
                {
                    out << "NO\n";
                    continue;
                }

                auto val = SnapFallbackPoint(x, y);
                if (!val)
                    out << "NO\n";
                else
                    out << "OK " << val->x << ' ' << val->y << ' ' << val->z << ' ' << val->headroom << '\n';
            }
            else if (cmd == "REACH")
            {
                float x = 0.0f, y = 0.0f, z = 0.0f;
                if (!(ls >> x >> y >> z) || !map)
                {
                    out << "NO unreachable\n";
                    continue;
                }

                std::string label;
                if (Reachable(x, y, z, label))
                    out << "OK " << label << '\n';
                else
                    out << "NO " << label << '\n';
            }
            else if (cmd == "PROBE")
            {
                float ax = 0.0f, ay = 0.0f, az = 0.0f, bx = 0.0f, by = 0.0f, bz = 0.0f;
                if (!(ls >> ax >> ay >> az >> bx >> by >> bz) || !map)
                {
                    out << "NO\n";
                    continue;
                }

                out << (ProbePath(ax, ay, az, bx, by, bz) ? "OK\n" : "NO\n");
            }
        }

        return out.str();
    }

    void Stop()
    {
        running = false;
        CancelBatch();
        if (workerThread.joinable())
            workerThread.join();

        ReleaseMap();
    }

    bool StartFileWorker(std::string const& dir)
    {
        Stop();
        workerDir = dir;
        std::error_code ec;
        std::filesystem::create_directories(workerDir, ec);
        if (ec)
            return false;

        running = true;
        workerThread = std::thread(
            [this]()
            {
                std::filesystem::path const dirPath(workerDir);
                std::filesystem::path const requestPath = dirPath / "request.txt";
                std::filesystem::path const responsePath = dirPath / "response.txt";
                while (running)
                {
                    std::error_code ec;
                    if (!std::filesystem::exists(requestPath, ec) || std::filesystem::exists(responsePath, ec))
                    {
                        std::this_thread::sleep_for(std::chrono::milliseconds(FILE_POLL_MS));
                        continue;
                    }

                    std::string const request = ReadTextFile(requestPath);
                    auto cancel = StartBatchCancel();
                    if (!running)
                    {
                        cancel->store(true);
                        WriteTextFileAtomic(responsePath, "ERROR worker stopped\n");
                        std::filesystem::remove(requestPath, ec);
                        continue;
                    }

                    struct Result
                    {
                        std::string response;
                    };
                    auto result = std::make_shared<Result>();
                    auto promise = std::make_shared<std::promise<void>>();
                    auto future = promise->get_future();
                    auto op = std::make_unique<GeometryBatchOperation>(
                        [this, request, result, promise, cancel]()
                        {
                            if (cancel->load())
                            {
                                result->response = "ERROR worker stopped\n";
                                promise->set_value();
                                return;
                            }

                            result->response = ProcessRequest(request);
                            promise->set_value();
                        });
                    if (!PlayerbotWorldThreadProcessor::instance().QueueOperation(std::move(op)))
                    {
                        result->response = "ERROR queue full\n";
                        promise->set_value();
                    }

                    bool completed = false;
                    while (running && !completed && !cancel->load())
                    {
                        completed =
                            future.wait_for(std::chrono::milliseconds(FILE_POLL_MS)) == std::future_status::ready;
                    }

                    if (!completed)
                    {
                        WriteTextFileAtomic(responsePath, "ERROR worker stopped\n");
                        std::filesystem::remove(requestPath, ec);
                        continue;
                    }

                    WriteTextFileAtomic(responsePath, result->response);
                    std::filesystem::remove(requestPath, ec);
                }
            });

        return true;
    }
};

QuestPoiZGeometryWorker& QuestPoiZGeometryWorker::Instance()
{
    static QuestPoiZGeometryWorker instance;
    return instance;
}

QuestPoiZGeometryWorker::QuestPoiZGeometryWorker() : _impl(std::make_unique<Impl>()) {}

QuestPoiZGeometryWorker::~QuestPoiZGeometryWorker() = default;

bool QuestPoiZGeometryWorker::ProcessFile(std::string const& requestPath, std::string const& responsePath)
{
    std::error_code ec;
    if (!std::filesystem::exists(requestPath, ec))
        return false;

    std::string const request = ReadTextFile(requestPath);
    std::string const response = _impl->ProcessRequest(request);
    return WriteTextFileAtomic(responsePath, response);
}

bool QuestPoiZGeometryWorker::StartFileWorker(std::string const& dir)
{
    bool const ok = _impl->StartFileWorker(dir);
    if (ok)
        LOG_INFO("playerbots", "Quest POI Z geometry worker watching {}", dir);

    return ok;
}

bool QuestPoiZGeometryWorker::IsFileWorkerRunning() const { return _impl->running; }

void QuestPoiZGeometryWorker::Stop() { _impl->Stop(); }
