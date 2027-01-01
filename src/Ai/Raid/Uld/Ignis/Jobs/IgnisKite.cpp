/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisKite.h"
#include "Creature.h"
#include "EncounterHelpers.h"
#include <algorithm>
#include <optional>

using namespace EncounterHelpers;

namespace UldIgnis
{
namespace
{
Unit* DrivenBy(IgnisState const& state, Player* tank)
{
    auto const held = state.driven.find(tank->GetGUID());
    Unit* construct = held != state.driven.end() ? AiOf(tank)->GetUnit(held->second) : nullptr;
    return construct && IsActivated(construct) && !IsBrittle(construct) ? construct : nullptr;
}

Position const& AssignedPool(Player* tank)
{
    return ConstructTankIndex(tank) == 1 ? ULDUAR_IGNIS_WATER_POOL_EAST : ULDUAR_IGNIS_WATER_POOL_WEST;
}

Position ShoreOf(Player* tank, Position const& pool)
{
    if (tank->GetExactDist2d(&pool) <= ULDUAR_IGNIS_WATER_STANDOFF)
        return tank->GetPosition();

    Point const water{pool.GetPositionX(), pool.GetPositionY()};
    return OnFloor(tank, Ahead(water, Bearing(water, At(tank)), ULDUAR_IGNIS_WATER_STANDOFF), pool.GetPositionZ(),
                   pool.GetPositionZ());
}

std::optional<Position> KiteGoal(Player* tank, Unit* construct)
{
    if (construct->GetVictim() != tank)
        return construct->GetPosition();

    Position const& pool = AssignedPool(tank);
    if (IsMolten(construct))
        return construct->GetExactDist2d(&pool) > ULDUAR_IGNIS_WATER_BRITTLE_RADIUS
                   ? std::optional<Position>(ShoreOf(tank, pool))
                   : std::nullopt;

    Creature* patch = Lowest(
        LitPatches(tank), [](Creature*) { return true; },
        [&pool](Creature* lit) { return lit->GetExactDist2d(&pool); });
    return patch && tank->GetExactDist2d(patch) > ULDUAR_IGNIS_SCORCHED_GROUND_PARK_DISTANCE
               ? std::optional<Position>(patch->GetPosition())
               : std::nullopt;
}
}

bool IgnisKiteAction::Execute(Event event)
{
    Unit* construct = ConstructToKite(bot);
    if (!construct)
        return false;

    if (CurrentTargetOf(bot) != construct)
        return Attack(construct);

    if (construct->GetVictim() != bot && botAI->DoSpecificAction("taunt spell", event, true))
        return true;

    std::optional<Position> const goal = KiteGoal(bot, construct);
    return goal && MoveTo(bot->GetMapId(), goal->GetPositionX(), goal->GetPositionY(), goal->GetPositionZ(), false,
                          false, false, true, MovementPriority::MOVEMENT_FORCED, true, false);
}

int8 ConstructTankIndex(Player* bot)
{
    if (!PlayerbotAI::IsTank(bot))
        return -1;

    return GetGroupAssistTank(bot, 0) == bot ? 0 : GetGroupAssistTank(bot, 1) == bot ? 1 : -1;
}

void ElectConstruct(IgnisState& state, Player* tank)
{
    if (DrivenBy(state, tank))
        return;

    state.driven.erase(tank->GetGUID());
    auto const free = [&state](Creature* construct)
    {
        return !IsBrittle(construct) && std::ranges::none_of(state.driven, [construct](auto const& held)
                                                             { return held.second == construct->GetGUID(); });
    };
    if (Creature* construct = NearestTo(tank, ActiveConstructs(tank), free))
        state.driven[tank->GetGUID()] = construct->GetGUID();
}

Unit* HeldConstruct(Player* tank)
{
    IgnisState const* state = StateOf(tank);
    return state ? DrivenBy(*state, tank) : nullptr;
}

Unit* ConstructToKite(Player* bot)
{
    return PlayerbotAI::IsTank(bot) && Engaged(bot) && ConstructTankIndex(bot) >= 0 ? HeldConstruct(bot) : nullptr;
}
}
