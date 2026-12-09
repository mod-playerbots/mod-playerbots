/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "LiquidUtils.h"

#include "DBCStores.h"
#include "Object.h"

namespace
{

bool IsInLiquid(LiquidData const& liquid, uint32 liquidTypes)
{
    return (liquid.Flags & liquidTypes) && (liquid.Status & MAP_LIQUID_STATUS_IN_CONTACT);
}

}  // namespace

namespace ai::liquid
{

bool IsHarmful(LiquidData const& liquid)
{
    if (IsInLiquid(liquid, MAP_LIQUID_TYPE_MAGMA))
        return true;

    // Other liquid spells (Wintergrasp, Serpentshrine Cavern) do not cause damage to a player.
    // In Serpentshrine Cavern, an area aura of the instance causes the water damage, not the liquid spell.
    if (!(liquid.Flags & MAP_LIQUID_TYPE_SLIME) || !(liquid.Status & MAP_LIQUID_STATUS_SWIMMING))
        return false;

    LiquidTypeEntry const* liquidType = sLiquidTypeStore.LookupEntry(liquid.Entry);
    return liquidType && liquidType->SpellId;
}

bool IsHarmfulAt(WorldObject* reference, float x, float y, float z)
{
    if (!reference || !reference->IsInWorld())
        return false;

    // Use the query that the core uses for the liquid status of a unit, so that the two results agree.
    PositionFullTerrainStatus status;
    reference->GetMap()->GetFullTerrainStatusForPosition(reference->GetPhaseMask(), x, y, z,
                                                         reference->GetCollisionHeight(), status);
    return IsHarmful(status.liquidInfo);
}

}  // namespace ai::liquid
