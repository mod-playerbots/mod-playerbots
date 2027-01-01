/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanVents.h"
#include "FlameLeviathanHazards.h"
#include "FlameLeviathanRam.h"
#include "UldScripts.h"
#include <algorithm>
#include <limits>

namespace UldFlameLeviathan
{
namespace
{
bool MayShock(Player* member, Unit* boss)
{
    Unit* hull = DrivenHull(member, NPC_SALVAGED_SIEGE_ENGINE);
    return hull && !hull->GetSpellHistory()->HasCooldown(SPELL_FL_ELECTROSHOCK) &&
           hull->GetPower(POWER_ENERGY) >= ULDUAR_FL_ELECTROSHOCK_COST &&
           InConeRange(hull, boss, ULDUAR_FL_ELECTROSHOCK_CONE_RADIUS) && IsCrewUsable(member) && !IsPursued(member);
}
}

void ElectVentReserve(FlameLeviathanState& state, Player* bot, Unit* boss)
{
    std::vector<Unit*> hulls;
    if (boss->HasAura(SPELL_FL_TOWER_OF_LIFE))
        for (Player* member : Raiders(bot))
            if (Unit* hull = DrivenHull(member, NPC_SALVAGED_SIEGE_ENGINE);
                hull && IsCrewUsable(member) && !IsPursued(member))
                hulls.push_back(hull);

    if (std::ranges::any_of(hulls, [&](Unit* hull) { return hull->GetGUID() == state.ventReserve; }))
        return;

    Unit* nearest = Lowest(
        hulls, [](Unit*) { return true; },
        [boss](Unit* hull) { return std::pair(hull->GetExactDist2d(boss), hull->GetGUID()); });
    state.ventReserve = nearest ? nearest->GetGUID() : ObjectGuid::Empty;
}

bool IsVentReserve(Player* member)
{
    Unit* hull = DrivenHull(member, NPC_SALVAGED_SIEGE_ENGINE);
    FlameLeviathanState const* state = StateOf(member);
    return hull && state && hull->GetGUID() == state->ventReserve;
}

bool IsVentInterrupter(Player* bot)
{
    Unit* boss = Boss(bot);
    if (!boss || !MayShock(bot, boss))
        return false;

    FlameLeviathanState const* state = StateOf(bot);
    if (ObjectGuid const claimed = state ? state->ventClaimedBy : ObjectGuid::Empty)
        return claimed == bot->GetGUID();

    auto const rank = [](Player* member)
    { return std::pair(-int32(member->GetVehicleBase()->GetPower(POWER_ENERGY)), member->GetGUID()); };
    return std::ranges::none_of(
        Raiders(bot),
        [&](Player* member) { return AiOf(member) && MayShock(member, boss) && rank(member) < rank(bot); });
}

uint32 MsToNextVent(Player* bot, Unit* boss)
{
    if (IsVentChanneling(boss))
        return 0;

    FlameLeviathanState const* state = StateOf(bot);
    if (!state || !state->pull.ventStartMs)
        return std::numeric_limits<uint32>::max();

    return ULDUAR_FL_VENT_INTERVAL_MS -
           getMSTimeDiff(state->pull.ventStartMs, getMSTime()) % ULDUAR_FL_VENT_INTERVAL_MS;
}

bool VentShotDue(Player* bot) { return IsVentChanneling(Boss(bot)) && IsVentInterrupter(bot); }

bool ShockVents(Player* bot)
{
    Unit* boss = Boss(bot);
    Unit* hull = bot->GetVehicleBase();
    if (!hull || hull->GetEntry() != NPC_SALVAGED_SIEGE_ENGINE || !IsVentChanneling(boss))
        return false;

    bool const dodging = MustClearRam(bot) || HazardAtHull(bot, IsVentReserve(bot) ? FL_TOWER_STORM : 0);
    if (!hull->HasInArc(ULDUAR_FL_ELECTROSHOCK_CONE_HALF_ANGLE * 2.0f, boss))
    {
        if (dodging)
            return false;

        hull->StopMoving();
    }

    if (!FaceForCone(hull, boss, ULDUAR_FL_ELECTROSHOCK_CONE_HALF_ANGLE, ULDUAR_FL_ELECTROSHOCK_CONE_RADIUS))
        return true;

    if (!AiOf(bot)->CanCastVehicleSpell(SPELL_FL_ELECTROSHOCK, boss))
    {
        if (dodging || !OnGlobalCooldown(hull, SPELL_FL_ELECTROSHOCK))
            return false;

        hull->StopMoving();
        return true;
    }

    if (!AiOf(bot)->CastVehicleSpell(SPELL_FL_ELECTROSHOCK, boss))
        return false;

    ClaimVentChannel(bot);
    bool const missed = IsVentChanneling(boss);
    StartCooldown(hull, SPELL_FL_ELECTROSHOCK,
                  missed ? ULDUAR_FL_ELECTROSHOCK_RETRY_MS : ULDUAR_FL_ELECTROSHOCK_COOLDOWN_MS);
    return true;
}
}
