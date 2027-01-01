/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDMIMIRONHAZARDS_H
#define PLAYERBOTS_ULDMIMIRONHAZARDS_H

#include "MimironCommon.h"
#include <limits>

namespace UldMimiron
{
struct MimironLegBurn
{
    float yards = 0.0f;
    uint32 overlap = 0;
};

struct MimironFirePick
{
    uint32 fire = std::numeric_limits<uint32>::max();
    float cost = 0.0f;

    bool Better(uint32 otherFire, float otherCost)
    {
        if (otherFire > fire || (otherFire == fire && otherCost >= cost))
            return false;

        fire = otherFire;
        cost = otherCost;
        return true;
    }
};

struct MimironBlast
{
    Point from;
    bool chased = false;
};

MimironFloor ReadFloor(Player* bot);
MimironFloor const& FloorOf(Player* bot);

std::optional<MimironBarrageWindow> const& BarrageOf(Player* bot);
bool BarrageSafe(Unit* vx001, std::optional<MimironBarrageWindow> const& window, Point at, float travelSeconds);
bool InBarrage(Player* bot);
float TravelSeconds(Player* bot, Point to);

std::optional<MimironSector> const& BurstOf(Player* bot);
bool InSector(Unit* vx001, std::optional<MimironSector> const& sector, Point at);

uint32 CountNear(std::vector<Point> const& nodes, Point at, float radius);
bool AnyNear(std::vector<Point> const& nodes, Point at, float radius);
std::optional<Point> ClosestTo(std::vector<Point> const& nodes, Point at, float within);
bool BurningAt(MimironFloor const& floor, Point at);
bool FireSafe(MimironFloor const& floor, Point at);
bool BombSafe(MimironFloor const& floor, Point at);
bool MineSafe(MimironFloor const& floor, Point at);
bool RocketSafe(MimironFloor const& floor, Point at);
bool ShockMelee(Player* bot);
bool ShockSafe(MimironFloor const& floor, Point at);
bool BlastSafe(Player* bot, MimironFloor const& floor, Point at);
bool SprayedBy(Stance const& lane, Point at, float halfWidth);
bool InSpray(MimironFloor const& floor, Point at, float halfWidth);
bool FireBotSafe(Player* bot, MimironFloor const& floor, Point at, float sirenRadius, float sprayHalfWidth);
bool Standable(Player* bot, MimironFloor const& floor, Point at);
bool OnRoomFloor(Position const& at);

uint32 LegHits(Point from, std::vector<Point> const& nodes, float radius, Point to);
bool LegFireSafe(Point from, MimironFloor const& floor, Point to);
bool LegMineSafe(Point from, MimironFloor const& floor, Point to);
bool LegRocketSafe(Point from, MimironFloor const& floor, Point to);
bool LegBombSafe(Point from, MimironFloor const& floor, Point to);
MimironLegBurn LegBurn(Point from, MimironFloor const& floor, Point to);
bool PathMineSafe(Player* bot, MimironFloor const& floor, Position const& to);

std::optional<MimironBlast> BlastNear(Player* bot, float within);

float HolderRadius(Player* bot);
bool HolderSafe(float holderRadius, Point at);
}

#endif
