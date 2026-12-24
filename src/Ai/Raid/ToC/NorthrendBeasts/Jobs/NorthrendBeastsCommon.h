/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCNORTHRENDBEASTSCOMMON_H
#define PLAYERBOTS_TOCNORTHRENDBEASTSCOMMON_H

#include <cstddef>

#include "Define.h"
#include "ObjectGuid.h"
#include "ToCData.h"

class Creature;
class Map;
class Player;
class PlayerbotAI;
class Unit;

namespace ToCNorthrendBeasts
{
using namespace TrialOfTheCrusaderHelpers;

enum class NorthrendBeast : uint8
{
    Gormok,
    Acidmaw,
    Dreadscale,
    Icehowl
};

enum class BeastsTankDuty : uint8
{
    None,
    Gormok,
    Icehowl,
    WormMobile,
    GormokSwap,
    WormStationary
};

inline constexpr uint32 BEASTS_STAGE_GORMOK = 1;
inline constexpr uint32 BEASTS_STAGE_WORMS = 2;
inline constexpr uint32 BEASTS_STAGE_ICEHOWL = 4;

size_t Index(NorthrendBeast beast);
size_t Index(BeastsTankDuty duty);
bool IsEngaged(Creature const* creature);
Creature* Resolve(Map* map, ObjectGuid const& guid);
Creature* ResolveEngaged(Map* map, ObjectGuid const& guid);
bool FreshStamp(bool valid, uint32 stampMs);
bool IsBeastsTank(Player* player);
}

#endif
