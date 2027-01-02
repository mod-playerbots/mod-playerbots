/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCJARAXXUSSTATE_H
#define PLAYERBOTS_TOCJARAXXUSSTATE_H

#include <unordered_map>
#include <vector>

#include "ObjectGuid.h"
#include "JaraxxusCommon.h"

namespace ToCJaraxxus
{
struct JaraxxusScan
{
    uint32 stampMs = 0;
    bool valid = false;
    std::vector<ObjectGuid> bosses;
    std::vector<ObjectGuid> portals;
    std::vector<ObjectGuid> volcanoes;
    std::vector<ObjectGuid> mistresses;
    std::vector<ObjectGuid> infernals;
    std::vector<Position> flames;
};

struct ThreatCapLatch
{
    bool capped = false;
    bool memoValid = false;
    uint32 memoMs = 0;
    bool value = false;
};

struct JaraxxusMine
{
    ThreatCapLatch threatCap;
};

struct JaraxxusState
{
    JaraxxusScan scan;
    std::unordered_map<ObjectGuid, JaraxxusMine> mine;
};

JaraxxusState const* StateOf(Player* bot);
JaraxxusScan const* ScanFor(Player* bot);
JaraxxusMine* Mine(Player* self);
void TickJaraxxus(PlayerbotAI* botAI);
}

#endif
