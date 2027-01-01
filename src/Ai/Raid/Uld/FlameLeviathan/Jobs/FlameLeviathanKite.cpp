/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanKite.h"
#include "FlameLeviathanHazards.h"
#include <algorithm>

namespace UldFlameLeviathan
{
namespace
{
std::vector<Position> const& Ring()
{
    static std::vector<Position> const ring = []
    {
        std::vector<Position> inset;
        for (Position const& corner : ULDUAR_FL_ARENA_CORNERS)
            inset.push_back(Toward(corner, ArenaCentre(), ULDUAR_FL_KITE_WALL_INSET));

        std::vector<Position> nodes;
        for (std::size_t i = 0; i < inset.size(); ++i)
            for (std::size_t const neighbour : {i + inset.size() - 1, i + 1})
                nodes.push_back(Toward(inset[i], inset[neighbour % inset.size()], ULDUAR_FL_KITE_CORNER_CHAMFER));

        return nodes;
    }();

    return ring;
}

int32 Wrapped(int32 node)
{
    int32 const count = static_cast<int32>(Ring().size());
    return (node + count) % count;
}
}

Position const& KiteNode(int32 node) { return Ring()[node]; }

int32 KiteAwayNode(Unit* hull, Unit* boss, std::vector<Unit*> const* fires, float margin)
{
    int32 best = -1;
    float bestTurn = -1.0f;
    for (int32 i = 0; i < static_cast<int32>(Ring().size()); ++i)
    {
        Position const& node = KiteNode(i);
        float const turn = TurnBetween(hull->GetAngle(&node), hull->GetAngle(boss));
        if (turn <= bestTurn || boss->GetExactDist2d(node) < ULDUAR_FL_KITE_BOSS_CLEARANCE ||
            hull->GetExactDist2d(node) <= ULDUAR_FL_KITE_ADVANCE_DIST)
            continue;

        if (fires && (turn < ULDUAR_FL_KITE_REROUTE_MIN_TURN ||
                      !AheadClear(hull, node, ULDUAR_FL_KITE_FIRE_LOOKAHEAD, *fires, margin) ||
                      !AheadClear(hull, node, ULDUAR_FL_KITE_REROUTE_LOOKAHEAD, *fires, margin)))
            continue;

        best = i;
        bestTurn = turn;
    }

    return best;
}

void TakeKiteNode(FlameLeviathanMine& mine, Unit* boss, int32 node)
{
    float const ahead = boss->GetExactDist2d(KiteNode(Wrapped(node + 1)));
    float const behind = boss->GetExactDist2d(KiteNode(Wrapped(node - 1)));
    mine.kiteNode = node;
    mine.kiteStep = ahead >= behind ? 1 : -1;
}

void AdvanceKite(FlameLeviathanMine& mine, Unit* hull, Unit* boss)
{
    auto const step = [&mine] { mine.kiteNode = Wrapped(mine.kiteNode + mine.kiteStep); };
    auto const blocked = [&]
    { return boss->GetExactDist2d(KiteNode(mine.kiteNode)) < ULDUAR_FL_KITE_BOSS_CLEARANCE; };

    if (mine.kiteNode < 0)
    {
        std::vector<Position> const& ring = Ring();
        auto const yards = [hull](Position const& node) { return hull->GetExactDist2d(node); };
        int32 const away = KiteAwayNode(hull, boss);
        TakeKiteNode(mine, boss, away >= 0 ? away : int32(std::ranges::min_element(ring, {}, yards) - ring.begin()));
        for (std::size_t i = 0; i < ring.size() && blocked(); ++i)
            step();
    }
    else if (hull->GetExactDist2d(KiteNode(mine.kiteNode)) <= ULDUAR_FL_KITE_ADVANCE_DIST)
    {
        step();
        if (blocked())
            step();
    }
}
}
