/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanBoarding.h"
#include "FlameLeviathanCatapult.h"
#include "FlameLeviathanCrew.h"
#include "FlameLeviathanHazards.h"
#include "FlameLeviathanPosts.h"
#include "FlameLeviathanStands.h"
#include "FlameLeviathanStateWrite.h"
#include "FlameLeviathanVents.h"
#include "UldScripts.h"

namespace UldFlameLeviathan
{
namespace
{
constexpr uint32 ULDUAR_FL_SCAN_INTERVAL_MS = 200;

Unit* DrivableUnder(Unit* unit)
{
    for (Unit* each = unit; each; each = each->GetVehicleBase())
        if (each->GetEntry() == NPC_SALVAGED_SIEGE_ENGINE || each->GetEntry() == NPC_SALVAGED_DEMOLISHER ||
            each->GetEntry() == NPC_VEHICLE_CHOPPER)
            return each;

    return nullptr;
}

void ResetPull(FlameLeviathanState& state)
{
    state.pull = {};
    state.ventClaimedBy = ObjectGuid::Empty;
    state.pursuedVehicle = ObjectGuid::Empty;
    state.ramTarget = ObjectGuid::Empty;
    state.ventReserve = ObjectGuid::Empty;
    state.furyArmed.clear();
    state.origin.clear();
    state.seatClaims.clear();
    state.pickup.clear();
    state.ferry.clear();
    state.drop.clear();
    state.yielded.clear();
    state.cratesTaken.clear();
    state.shutdown = false;
    state.catapultSlots = 0;
    for (auto& [guid, mine] : state.mine)
        mine.barrels = {};
}

void TickVentChannel(FlameLeviathanState& state, Unit* boss)
{
    bool const channeling = IsVentChanneling(boss);
    if (!channeling)
        state.ventClaimedBy = ObjectGuid::Empty;
    else if (!state.pull.ventChanneling)
        state.pull.ventStartMs = getMSTime();

    state.pull.ventChanneling = channeling;
}

void TickHulls(FlameLeviathanState& state, Player* bot, Unit* boss)
{
    ObjectGuid pursued;
    for (Player* member : Raiders(bot))
    {
        Unit* hull = member->IsAlive() ? HullOf(member) : nullptr;
        if (!hull)
            continue;

        if (!pursued && hull->HasAura(SPELL_FL_PURSUED))
            pursued = hull->GetGUID();

        if (state.ventClaimedBy == member->GetGUID() && !IsCrewUsable(member))
            state.ventClaimedBy = ObjectGuid::Empty;
    }

    Unit* rammed = pursued ? nullptr : DrivableUnder(boss->GetVictim());
    state.pursuedVehicle = pursued;
    state.ramTarget = rammed ? rammed->GetGUID() : ObjectGuid::Empty;
}
}

void TickFlameLeviathan(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot->GetMapId() != ULDUAR_MAP_ID)
        return;

    ForgetView(bot);
    FlameLeviathanState& state = WritableState(bot);
    DealSeats(state, bot);
    if (state.scanMs && GetMSTimeDiffToNow(state.scanMs) < ULDUAR_FL_SCAN_INTERVAL_MS)
        return;

    state.scanMs = getMSTime();
    Unit* boss = Boss(bot);
    if (!boss || !boss->IsInCombat())
    {
        ResetPull(state);
        return;
    }

    TickVentChannel(state, boss);
    TickHodirsFury(state, bot);
    TickHulls(state, bot, boss);
    ElectVentReserve(state, bot, boss);
    OrderSiegeEngines(state, bot, boss);
    TickTurrets(state, boss);
    TickSeats(state, bot);
    TickCatapultSlots(state, bot, boss);
    TickStands(state, bot, boss);
}
}
