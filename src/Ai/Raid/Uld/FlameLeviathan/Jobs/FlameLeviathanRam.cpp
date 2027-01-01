/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanRam.h"
#include "FlameLeviathanState.h"

namespace UldFlameLeviathan
{
Unit* PursuedVehicle(Player* bot)
{
    FlameLeviathanState const* state = StateOf(bot);
    return state ? AiOf(bot)->GetUnit(state->pursuedVehicle) : nullptr;
}

Unit* RamCentre(Player* bot)
{
    Unit* pursued = PursuedVehicle(bot);
    FlameLeviathanState const* state = StateOf(bot);
    return pursued || !state ? pursued : AiOf(bot)->GetUnit(state->ramTarget);
}

bool IsChased(Player* member)
{
    if (IsPursued(member))
        return true;

    Unit* hull = HullOf(member);
    FlameLeviathanState const* state = StateOf(member);
    return hull && state && hull->GetGUID() == state->ramTarget;
}

bool MustClearRam(Player* bot)
{
    Unit* boss = Boss(bot);
    Unit* hull = HullOf(bot);
    Unit* centre = IsChased(bot) ? nullptr : RamCentre(bot);
    return boss && hull && centre && centre != hull && !IsShutdown(boss) &&
           boss->IsWithinCombatRange(centre, ULDUAR_FL_BATTERING_RAM_CAST_RANGE) &&
           hull->GetExactDist2d(centre) <= ULDUAR_FL_BATTERING_RAM_RADIUS + hull->GetObjectSize();
}
}
