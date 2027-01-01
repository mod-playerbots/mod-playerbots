/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanPosts.h"
#include "FlameLeviathanVents.h"
#include "UldScripts.h"
#include <algorithm>

namespace UldFlameLeviathan
{
void OrderSiegeEngines(FlameLeviathanState& state, Player* bot, Unit* boss)
{
    if (!boss->HasAura(SPELL_FL_TOWER_OF_LIFE))
        return;

    std::vector<ObjectGuid> driven;
    std::vector<ObjectGuid> posting;
    for (Player* member : Raiders(bot))
        if (Unit* hull = DrivenHull(member, NPC_SALVAGED_SIEGE_ENGINE))
        {
            driven.push_back(hull->GetGUID());
            if (!IsPursued(member) && IsCrewUsable(member) && hull->GetGUID() != state.ventReserve)
                posting.push_back(hull->GetGUID());
        }

    std::vector<ObjectGuid>& order = state.pull.siegeOrder;
    if (order.empty() && !posting.empty())
    {
        order = driven;
        std::sort(order.begin(), order.end());
    }

    for (ObjectGuid const& hull : posting)
        if (!Has(order, hull))
            order.push_back(hull);
}

std::optional<uint8> CornerPost(Player* driver)
{
    Unit* boss = Boss(driver);
    Unit* hull = DrivenHull(driver, NPC_SALVAGED_SIEGE_ENGINE);
    FlameLeviathanState const* state = StateOf(driver);
    if (!boss || !hull || !state || !boss->HasAura(SPELL_FL_TOWER_OF_LIFE) || IsPursued(driver) ||
        !IsCrewUsable(driver) || IsVentReserve(driver))
        return std::nullopt;

    std::vector<ObjectGuid> const& order = state->pull.siegeOrder;
    auto const rankOf = [&order](ObjectGuid guid) -> std::size_t
    { return std::ranges::find(order, guid) - order.begin(); };
    std::size_t rank = rankOf(hull->GetGUID());
    if (rank == 0)
        rank = rankOf(state->ventReserve);

    return rank > 0 && rank < order.size() && rank <= ULDUAR_FL_ARENA_CORNERS.size() ? std::optional<uint8>(rank - 1)
                                                                                    : std::nullopt;
}
}
