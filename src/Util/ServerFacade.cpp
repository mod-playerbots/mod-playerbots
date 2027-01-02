/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ServerFacade.h"
#include "Creature.h"
#include "DBCStores.h"
#include "Map.h"
#include "Player.h"
#include "TargetedMovementGenerator.h"
#include "WorldSession.h"

float ServerFacade::GetDistance2d(Unit* unit, WorldObject* wo)
{
    ASSERT_NOTNULL(unit);
    ASSERT_NOTNULL(wo);

    float dist = unit->GetDistance2d(wo);
    return std::round(dist * 10.0f) / 10.0f;
}

float ServerFacade::GetDistance2d(Unit* unit, float x, float y)
{
    float dist = unit->GetDistance2d(x, y);
    return std::round(dist * 10.0f) / 10.0f;
}

bool ServerFacade::IsDistanceLessThan(float dist1, float dist2)
{
    // return dist1 - dist2 < sPlayerbotAIConfig.TargetPosRecalcDistance;
    return dist1 < dist2;
}

bool ServerFacade::IsDistanceGreaterThan(float dist1, float dist2)
{
    // return dist1 - dist2 > sPlayerbotAIConfig.TargetPosRecalcDistance;
    return dist1 > dist2;
}

bool ServerFacade::IsDistanceGreaterOrEqualThan(float dist1, float dist2) { return !IsDistanceLessThan(dist1, dist2); }

bool ServerFacade::IsDistanceLessOrEqualThan(float dist1, float dist2) { return !IsDistanceGreaterThan(dist1, dist2); }

void ServerFacade::SetFacingTo(Player* bot, WorldObject* wo, bool /*force*/)
{
    if (!bot)
        return;

    float angle = bot->GetAngle(wo);

    // if (!force && bot->isMoving())
    //     bot->SetFacingTo(bot->GetAngle(wo));
    // else
    // {
    bot->SetOrientation(angle);

    if (!bot->IsRooted())
    {
        // The client sets these flags while it smooths a movement, but the packet does not include the smoothing time.
        // A SelfBot's client can then divide by 0, which corrupts the player's facing and can crash the client.
        bot->RemoveExtraUnitMovementFlag(MOVEMENTFLAG2_INTERPOLATED_MOVEMENT | MOVEMENTFLAG2_INTERPOLATED_TURNING |
                                         MOVEMENTFLAG2_INTERPOLATED_PITCHING);

        // enforce (bool self) true otherwhise when using real-client with SelfBot wont
        // recieve update; e.g. will not face the target when using (mostly ranged) attack
        bot->SendMovementFlagUpdate(true);
    }
}

Unit* ServerFacade::GetChaseTarget(Unit* target)
{
    MovementGenerator* movementGen = target->GetMotionMaster()->top();
    if (movementGen && movementGen->GetMovementGeneratorType() == CHASE_MOTION_TYPE)
    {
        if (target->IsPlayer())
        {
            return static_cast<ChaseMovementGenerator<Player> const*>(movementGen)->GetTarget();
        }

        return static_cast<ChaseMovementGenerator<Creature> const*>(movementGen)->GetTarget();
    }

    return nullptr;
}

void ServerFacade::SendPacket(Player* player, WorldPacket* packet)
{
    player->GetSession()->SendPacket(packet);
}

bool ServerFacade::IsHarmfulLiquid(LiquidData const& liquid)
{
    if ((liquid.Flags & MAP_LIQUID_TYPE_MAGMA) && (liquid.Status & MAP_LIQUID_STATUS_IN_CONTACT))
        return true;

    // Other liquid spells (Wintergrasp, Serpentshrine Cavern) do not cause damage to a player.
    // In Serpentshrine Cavern, an area aura of the instance causes the water damage, not the liquid spell.
    if (!(liquid.Flags & MAP_LIQUID_TYPE_SLIME) || !(liquid.Status & MAP_LIQUID_STATUS_SWIMMING))
        return false;

    LiquidTypeEntry const* liquidType = sLiquidTypeStore.LookupEntry(liquid.Entry);
    return liquidType && liquidType->SpellId;
}

bool ServerFacade::IsHarmfulLiquidAt(WorldObject* reference, float x, float y, float z)
{
    if (!reference || !reference->IsInWorld())
        return false;

    // Use the query that the core uses for the liquid status of a unit, so that the two results agree.
    PositionFullTerrainStatus status;
    reference->GetMap()->GetFullTerrainStatusForPosition(reference->GetPhaseMask(), x, y, z,
                                                         reference->GetCollisionHeight(), status);
    return IsHarmfulLiquid(status.liquidInfo);
}
