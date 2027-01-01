/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisTanks.h"
#include "Creature.h"
#include "Map.h"

namespace UldIgnis
{
namespace
{
bool IsScorching(Unit* boss) { return HasEither(boss, SPELL_IGNIS_SCORCH, SPELL_IGNIS_SCORCH_25); }

Position MainTankSpot(Player* bot)
{
    IgnisState const* state = StateOf(bot);
    int const slot = state ? state->arc.slot : 0;
    float const anchorZ = ULDUAR_IGNIS_BOSS_ANCHOR.GetPositionZ();
    Position spot = OnFloor(bot,
                            Ahead({ULDUAR_IGNIS_BOSS_ANCHOR.GetPositionX(), ULDUAR_IGNIS_BOSS_ANCHOR.GetPositionY()},
                                  ULDUAR_IGNIS_TANK_BEARING + (slot - 1) * ULDUAR_IGNIS_TANK_ARC_STEP,
                                  ULDUAR_IGNIS_TANK_RADIUS),
                            anchorZ, anchorZ);
    bot->GetMap()->CheckCollisionAndGetValidCoords(bot, bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                                                   spot.m_positionX, spot.m_positionY, spot.m_positionZ, false);
    return spot;
}

Position LegTo(Player* bot, Unit* boss, Position const& spot)
{
    if (bot->GetExactDist2d(&spot) <= ULDUAR_IGNIS_TANK_DRAG_LEG ||
        boss->GetExactDist(&spot) < bot->GetMeleeRange(boss))
        return spot;

    float const bearing = Bearing(At(bot), {spot.GetPositionX(), spot.GetPositionY()});
    return OnFloor(bot, Ahead(At(bot), bearing, ULDUAR_IGNIS_TANK_DRAG_LEG), bot->GetPositionZ(), spot.GetPositionZ());
}
}

void StepArc(IgnisArc& arc, Unit* boss)
{
    bool const scorchUp = IsScorching(boss);
    if (scorchUp && !arc.scorchUp)
        arc.slot = (arc.slot + 1) % ULDUAR_IGNIS_TANK_ARC_SLOTS;

    arc.scorchUp = scorchUp;
}

bool MainTankOffSpot(Player* bot)
{
    if (!PlayerbotAI::IsMainTank(bot) || !Engaged(bot) || ViewOf(bot).boss->GetVictim() != bot)
        return false;

    Position const spot = MainTankSpot(bot);
    return bot->GetExactDist2d(&spot) > ULDUAR_IGNIS_TANK_SPOT_TOLERANCE;
}

bool DragToSpot(RaidWalkAction& act, Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    if (!MainTankOffSpot(bot) || (!bot->IsWithinMeleeRange(boss) && !IsScorching(boss)))
        return false;

    Position const leg = LegTo(bot, boss, MainTankSpot(bot));
    return act.MoveTo(bot->GetMapId(), leg.GetPositionX(), leg.GetPositionY(), leg.GetPositionZ(), false, false, false,
                      true, MovementPriority::MOVEMENT_COMBAT);
}
}
