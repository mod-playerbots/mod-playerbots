/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCFACTIONCHAMPIONSBALLSTATE_H
#define PLAYERBOTS_TOCFACTIONCHAMPIONSBALLSTATE_H

#include <optional>
#include <unordered_map>

#include "ObjectGuid.h"
#include "Position.h"

class Player;
class PlayerbotAI;

namespace ToCFactionChampionsFight
{
struct Run
{
    uint32 sinceMs = 0;
    Position spot;
};

struct CycloneStand
{
    ObjectGuid kill;
    ObjectGuid healer;
    Position spot;
};

struct BallMine
{
    std::optional<Run> run;
    std::optional<Run> step;
    std::optional<Run> kite;
    std::optional<uint32> stepEndMs;
};

struct BallState
{
    std::unordered_map<ObjectGuid, uint32> opener;
    std::unordered_map<ObjectGuid, ObjectGuid> cyclone;

    uint32 memoMs = 0;
    bool memoValid = false;
    std::unordered_map<ObjectGuid, BallMine> mine;
    std::unordered_map<ObjectGuid, CycloneStand> cycloneStands;
    std::unordered_map<ObjectGuid, uint32> castBreaks;
};

BallState const* BallOf(PlayerbotAI* botAI);
BallMine* BallMineFor(Player* self);
BallMine const* BallMineOf(Player* self);
void TickFactionChampionsBall(PlayerbotAI* botAI);
}

#endif
