/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisKite.h"

#include <unordered_map>
#include <vector>

#include "Creature.h"
#include "EncounterHelpers.h"
#include "IgnisState.h"
#include "Map.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Unit.h"

using namespace EncounterHelpers;

namespace UldIgnis
{
namespace
{
Unit* HeldIgnisConstruct(std::unordered_map<ObjectGuid, ObjectGuid> const& driven, PlayerbotAI* botAI, Player* tank)
{
    auto const held = driven.find(tank->GetGUID());
    if (held == driven.end())
        return nullptr;

    Unit* construct = botAI->GetUnit(held->second);

    return IsIgnisConstructActivated(construct) && !IsIgnisConstructBrittle(construct) ? construct : nullptr;
}
}

Unit* GetIgnisHeldConstruct(PlayerbotAI* botAI, Player* tank)
{
    if (!tank)
        return nullptr;

    IgnisState const* state = IgnisStateOf(tank);
    if (!state)
        return nullptr;

    return HeldIgnisConstruct(state->driven, botAI, tank);
}

void ElectIgnisDrivenConstruct(IgnisState& state, PlayerbotAI* botAI, Player* tank)
{
    if (HeldIgnisConstruct(state.driven, botAI, tank))
        return;

    auto& driven = state.driven;

    ObjectGuid const tankGuid = tank->GetGUID();
    driven.erase(tankGuid);

    Unit* construct = GetNearestIgnisConstructMatching(tank, [&driven, &tankGuid](Unit const* candidate)
    {
        if (IsIgnisConstructBrittle(candidate))
            return false;

        for (auto const& entry : driven)
            if (entry.first != tankGuid && entry.second == candidate->GetGUID())
                return false;

        return true;
    });

    if (!construct)
        return;

    driven[tankGuid] = construct->GetGUID();
}

Unit* GetIgnisAssignedScorchedGround(PlayerbotAI* /*botAI*/, WorldObject const* from, int8 tankIndex)
{
    if (!from)
        return nullptr;

    std::vector<Creature*> patches;
    CollectIgnisRoomCreatures(from, NPC_IGNIS_SCORCHED_GROUND, patches);

    Position const& assigned = GetIgnisAssignedWaterPool(tankIndex);

    Unit* best = nullptr;
    float bestDistance = 0.0f;

    for (Creature* patch : patches)
    {
        if (!patch->IsAlive())
            continue;

        Position const& pool = GetIgnisNearestWaterPool(patch);
        if (patch->GetExactDist2d(&pool) <= ULDUAR_IGNIS_SCORCHED_GROUND_INERT_WATER_RADIUS)
            continue;

        float const distance = patch->GetExactDist2d(&assigned);
        if (best && distance >= bestDistance)
            continue;

        best = patch;
        bestDistance = distance;
    }

    return best;
}

int8 GetIgnisConstructTankIndex(Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return -1;

    if (GetGroupAssistTank(bot, 0) == bot)
        return 0;

    if (GetGroupAssistTank(bot, 1) == bot)
        return 1;

    return -1;
}

Position const& GetIgnisAssignedWaterPool(int8 tankIndex)
{
    return tankIndex == 1 ? ULDUAR_IGNIS_WATER_POOL_EAST : ULDUAR_IGNIS_WATER_POOL_WEST;
}

Position GetIgnisWaterApproach(Player* tank, Position const& pool)
{
    float const distance = tank->GetExactDist2d(&pool);
    if (distance <= ULDUAR_IGNIS_WATER_STANDOFF)
        return tank->GetPosition();

    float const ratio = ULDUAR_IGNIS_WATER_STANDOFF / distance;
    float const x = pool.GetPositionX() + (tank->GetPositionX() - pool.GetPositionX()) * ratio;
    float const y = pool.GetPositionY() + (tank->GetPositionY() - pool.GetPositionY()) * ratio;

    float z = tank->GetMapWaterOrGroundLevel(x, y, pool.GetPositionZ());
    if (z <= INVALID_HEIGHT)
        z = pool.GetPositionZ();

    return Position(x, y, z);
}

bool IsIgnisConstructTankDue(PlayerbotAI* botAI, Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return false;

    if (!IsIgnisEngaged(botAI))
        return false;

    if (GetIgnisConstructTankIndex(bot) < 0)
        return false;

    return GetIgnisHeldConstruct(botAI, bot) != nullptr;
}
}
