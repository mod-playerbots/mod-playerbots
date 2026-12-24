/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanVents.h"

#include <limits>

#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "UldScripts.h"
#include "Unit.h"

namespace UldFlameLeviathan
{
static bool FlameLeviathanCanElectroshock(Unit* siegeEngine, Unit* boss)
{
    return siegeEngine && boss && !siegeEngine->GetSpellHistory()->HasCooldown(SPELL_FL_ELECTROSHOCK) &&
           siegeEngine->GetPower(POWER_ENERGY) >= ULDUAR_FL_ELECTROSHOCK_COST &&
           FlameLeviathanInConeRange(siegeEngine, boss, ULDUAR_FL_ELECTROSHOCK_CONE_RADIUS);
}

void ElectVentReserve(FlameLeviathanState& state, Player* bot, Unit* boss)
{
    Group* group = bot->GetGroup();
    if (!group || !boss->HasAura(SPELL_FL_TOWER_OF_LIFE))
    {
        state.ventReserve = ObjectGuid::Empty;
        return;
    }

    Unit* best = nullptr;
    float bestDist = 0.0f;
    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* member = gref->GetSource();
        if (!member || !FlameLeviathanIsDriver(member))
            continue;

        Unit* hull = member->GetVehicleBase();
        if (!hull || hull->GetEntry() != NPC_SALVAGED_SIEGE_ENGINE)
            continue;

        if (!FlameLeviathanCrewUsable(member) || FlameLeviathanIsPursued(member))
            continue;

        if (hull->GetGUID() == state.ventReserve)
            return;

        float const dist = hull->GetExactDist2d(boss);
        if (!best || dist < bestDist || (dist == bestDist && hull->GetGUID() < best->GetGUID()))
        {
            best = hull;
            bestDist = dist;
        }
    }

    state.ventReserve = best ? best->GetGUID() : ObjectGuid::Empty;
}

bool FlameLeviathanIsVentInterrupter(PlayerbotAI* botAI, Player* bot)
{
    Unit* base = bot ? bot->GetVehicleBase() : nullptr;
    if (!base || base->GetEntry() != NPC_SALVAGED_SIEGE_ENGINE)
        return false;

    Unit* boss = FlameLeviathanBoss(botAI);
    if (!FlameLeviathanCanElectroshock(base, boss))
        return false;

    if (!FlameLeviathanCrewUsable(bot) || FlameLeviathanIsPursued(bot))
        return false;

    FlameLeviathanState const* state = FlameLeviathanStateOf(bot);
    ObjectGuid const claimed = state ? state->ventClaimedBy : ObjectGuid::Empty;
    if (claimed)
        return claimed == bot->GetGUID();

    Group* group = bot->GetGroup();
    if (!group)
        return true;

    uint32 const myEnergy = base->GetPower(POWER_ENERGY);
    ObjectGuid const myGuid = bot->GetGUID();

    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* member = gref->GetSource();
        if (!member || member == bot || !FlameLeviathanCrewUsable(member) || FlameLeviathanIsPursued(member))
            continue;

        Unit* memberBase = member->GetVehicleBase();
        if (!memberBase || memberBase->GetEntry() != NPC_SALVAGED_SIEGE_ENGINE)
            continue;

        if (!FlameLeviathanCanElectroshock(memberBase, boss))
            continue;

        uint32 const energy = memberBase->GetPower(POWER_ENERGY);

        if (energy > myEnergy || (energy == myEnergy && member->GetGUID() < myGuid))
            return false;
    }

    return true;
}

uint32 FlameLeviathanMsToNextVent(Player* bot, Unit* boss)
{
    if (FlameLeviathanIsVentChanneling(boss))
        return 0;

    FlameLeviathanState const* state = bot ? FlameLeviathanStateOf(bot) : nullptr;
    uint32 const start = state ? state->ventStartMs : 0;
    if (!start)
        return std::numeric_limits<uint32>::max();

    return ULDUAR_FL_VENT_INTERVAL_MS - getMSTimeDiff(start, getMSTime()) % ULDUAR_FL_VENT_INTERVAL_MS;
}

bool FlameLeviathanVentWindowOpen(Player* bot, Unit* boss)
{
    uint32 const toVent = FlameLeviathanMsToNextVent(bot, boss);
    return toVent == 0 || toVent <= ULDUAR_FL_VENT_RUSH_LEAD_MS;
}

bool FlameLeviathanIsVentReserve(Player* bot)
{
    Unit* hull = bot && FlameLeviathanIsDriver(bot) ? bot->GetVehicleBase() : nullptr;
    FlameLeviathanState const* state = bot ? FlameLeviathanStateOf(bot) : nullptr;
    ObjectGuid const reserve = state ? state->ventReserve : ObjectGuid::Empty;
    return hull && reserve && hull->GetGUID() == reserve;
}

bool FlameLeviathanVentShotDue(PlayerbotAI* botAI, Player* bot)
{
    Unit* vehicleBase = bot->GetVehicleBase();
    if (!vehicleBase || vehicleBase->GetEntry() != NPC_SALVAGED_SIEGE_ENGINE)
        return false;

    if (!FlameLeviathanIsVentChanneling(FlameLeviathanBoss(botAI)))
        return false;

    return FlameLeviathanIsVentInterrupter(botAI, bot);
}
}
