/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NorthrendBeastsCommon.h"

#include "Creature.h"
#include "Map.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"

namespace ToCNorthrendBeasts
{
namespace
{
constexpr uint32 BEASTS_STALE_MS = 2000;
}

size_t Index(NorthrendBeast beast) { return static_cast<size_t>(beast); }

size_t Index(BeastsTankDuty duty) { return static_cast<size_t>(duty); }

bool IsEngaged(Creature const* creature) { return creature && creature->IsAlive() && creature->IsInCombat(); }

Creature* Resolve(Map* map, ObjectGuid const& guid) { return guid.IsEmpty() ? nullptr : map->GetCreature(guid); }

Creature* ResolveEngaged(Map* map, ObjectGuid const& guid)
{
    Creature* creature = Resolve(map, guid);
    return IsEngaged(creature) ? creature : nullptr;
}

bool FreshStamp(bool valid, uint32 stampMs) { return valid && getMSTimeDiff(stampMs, getMSTime()) <= BEASTS_STALE_MS; }

bool IsBeastsTank(Player* player)
{
    return player && (PlayerbotAI::IsTank(player) || PlayerbotAI::IsTank(player, true));
}
}
