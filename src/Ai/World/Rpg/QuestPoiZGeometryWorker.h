/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_QUESTPOIZGEOMETRYWORKER_H
#define PLAYERBOTS_QUESTPOIZGEOMETRYWORKER_H

#include <memory>
#include <string>

// Native world-server worker for the geometry-heavy part of the quest POI Z bake.
// It answers batched text requests with core Map/VMAP/MMap/PathGenerator results so the
// offline Python planner does not need to emulate the map geometry.
class QuestPoiZGeometryWorker
{
public:
    static QuestPoiZGeometryWorker& Instance();

    // Runs one request file on the calling (world) thread and writes the response file.
    bool ProcessFile(std::string const& requestPath, std::string const& responsePath);

    // Watches dir/request.txt and writes dir/response.txt until Stop() is called.
    bool StartFileWorker(std::string const& dir);
    bool IsFileWorkerRunning() const;
    void Stop();

private:
    QuestPoiZGeometryWorker();
    ~QuestPoiZGeometryWorker();
    QuestPoiZGeometryWorker(QuestPoiZGeometryWorker const&) = delete;
    QuestPoiZGeometryWorker& operator=(QuestPoiZGeometryWorker const&) = delete;

    struct Impl;
    std::unique_ptr<Impl> _impl;
};

#endif
