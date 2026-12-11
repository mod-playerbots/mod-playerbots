/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanKite.h"

#include <cmath>

#include "FlameLeviathanHazards.h"
#include "Unit.h"

namespace UldFlameLeviathan
{
namespace
{
float TurnFrom(float bearing, float reference)
{
    float const turn = Position::NormalizeOrientation(bearing - reference);
    return turn > float(M_PI) ? 2.0f * float(M_PI) - turn : turn;
}
}

Position PointToward(Position const& from, Position const& to, float maxDist)
{
    float const dist = from.GetExactDist2d(to);
    if (dist <= maxDist)
        return to;

    float const scale = maxDist / dist;
    return Position(from.GetPositionX() + (to.GetPositionX() - from.GetPositionX()) * scale,
                    from.GetPositionY() + (to.GetPositionY() - from.GetPositionY()) * scale, from.GetPositionZ());
}

int32 KiteAwayNode(Unit* vehicle, Unit* boss, std::vector<Position> const& ring, std::vector<Unit*> const* fires,
                   float margin)
{
    Position const here = vehicle->GetPosition();
    float const toBoss = vehicle->GetAngle(boss);
    int32 best = -1;
    float bestTurn = -1.0f;
    for (int32 i = 0; i < static_cast<int32>(ring.size()); ++i)
    {
        Position const& node = ring[i];
        if (node.GetExactDist2d(boss->GetPositionX(), boss->GetPositionY()) < ULDUAR_FL_KITE_BOSS_CLEARANCE ||
            vehicle->GetExactDist2d(node) <= ULDUAR_FL_KITE_ADVANCE_DIST)
            continue;

        float const turn = TurnFrom(vehicle->GetAngle(&node), toBoss);
        if (fires && (turn < ULDUAR_FL_KITE_REROUTE_MIN_TURN ||
                      !LegClearOfHazards(vehicle, here, PointToward(here, node, ULDUAR_FL_KITE_FIRE_LOOKAHEAD),
                                         *fires, margin) ||
                      !LegClearOfHazards(vehicle, here, PointToward(here, node, ULDUAR_FL_KITE_REROUTE_LOOKAHEAD),
                                         *fires, margin)))
            continue;

        if (turn > bestTurn)
        {
            best = i;
            bestTurn = turn;
        }
    }

    return best;
}

std::vector<Position> const& FlameLeviathanKiteRing()
{
    static std::vector<Position> const ring = []
    {
        std::vector<Position> nodes;
        size_t const count = ULDUAR_FL_ARENA_CORNERS.size();

        float centreX = 0.0f;
        float centreY = 0.0f;
        for (Position const& corner : ULDUAR_FL_ARENA_CORNERS)
        {
            centreX += corner.GetPositionX();
            centreY += corner.GetPositionY();
        }
        centreX /= static_cast<float>(count);
        centreY /= static_cast<float>(count);

        std::vector<Position> inset;
        inset.reserve(count);
        for (Position const& corner : ULDUAR_FL_ARENA_CORNERS)
        {
            float dx = centreX - corner.GetPositionX();
            float dy = centreY - corner.GetPositionY();
            float const len = std::sqrt(dx * dx + dy * dy);
            if (len > 0.0f)
            {
                dx /= len;
                dy /= len;
            }
            inset.emplace_back(corner.GetPositionX() + dx * ULDUAR_FL_KITE_WALL_INSET,
                               corner.GetPositionY() + dy * ULDUAR_FL_KITE_WALL_INSET,
                               corner.GetPositionZ());
        }

        auto towards = [](Position const& from, Position const& to)
        {
            float dx = to.GetPositionX() - from.GetPositionX();
            float dy = to.GetPositionY() - from.GetPositionY();
            float const len = std::sqrt(dx * dx + dy * dy);
            if (len > 0.0f)
            {
                dx /= len;
                dy /= len;
            }
            return Position(from.GetPositionX() + dx * ULDUAR_FL_KITE_CORNER_CHAMFER,
                            from.GetPositionY() + dy * ULDUAR_FL_KITE_CORNER_CHAMFER,
                            from.GetPositionZ());
        };

        for (size_t i = 0; i < count; ++i)
        {
            Position const& prev = inset[(i + count - 1) % count];
            Position const& next = inset[(i + 1) % count];
            nodes.push_back(towards(inset[i], prev));
            nodes.push_back(towards(inset[i], next));
        }

        return nodes;
    }();

    return ring;
}
}
