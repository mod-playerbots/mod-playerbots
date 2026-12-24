/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanState.h"

#include "FlameLeviathanBoarding.h"
#include "FlameLeviathanCatapult.h"
#include "FlameLeviathanCrew.h"
#include "FlameLeviathanHazards.h"
#include "FlameLeviathanPosts.h"
#include "FlameLeviathanStateWrite.h"
#include "FlameLeviathanVents.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include "UldScripts.h"
#include "Unit.h"

namespace UldFlameLeviathan
{
namespace
{
constexpr uint32 ULDUAR_FL_SCAN_INTERVAL_MS = 200;

Unit* FlameLeviathanHullOf(Unit* unit)
{
    for (Unit* each = unit; each; each = each->GetVehicleBase())
    {
        switch (each->GetEntry())
        {
            case NPC_SALVAGED_SIEGE_ENGINE:
            case NPC_SALVAGED_DEMOLISHER:
            case NPC_VEHICLE_CHOPPER:
                return each;
            default:
                break;
        }
    }

    return nullptr;
}

void TickFlameLeviathan(PlayerbotAI* botAI, Player* bot)
{
    FlameLeviathanState& state = FlameLeviathanStateFor(bot);
    DealFlameLeviathanSeats(state, botAI, bot);
    if (state.scanMs && GetMSTimeDiffToNow(state.scanMs) < ULDUAR_FL_SCAN_INTERVAL_MS)
        return;

    state.scanMs = getMSTime();

    Unit* boss = FlameLeviathanBoss(botAI);

    if (!boss || !boss->IsInCombat())
    {
        state.ventClaimedBy = ObjectGuid::Empty;
        state.pursuedVehicle = ObjectGuid::Empty;
        state.ramTarget = ObjectGuid::Empty;
        state.ventReserve = ObjectGuid::Empty;
        state.ventStartMs = 0;
        state.ventChanneling = false;
        state.frozen.clear();
        state.siegeOrder.clear();
        state.furyReticles.clear();
        state.furyStunnedMs.clear();
        state.furyArmed.clear();
        state.origin.clear();
        state.gunSeats.clear();
        state.seatClaims.clear();
        state.claimMs.clear();
        state.catapultSends.clear();
        state.catapultLastSend.clear();
        state.catapultSendSeq = 0;
        state.pickup.clear();
        state.pickupMs.clear();
        state.ferry.clear();
        state.drop.clear();
        state.yielded.clear();
        state.cratesTaken.clear();
        state.shutdown = false;
        state.shutdownSoon = false;
        state.riders = 0;
        return;
    }

    bool const channeling = FlameLeviathanIsVentChanneling(boss);
    if (!channeling)
        state.ventClaimedBy = ObjectGuid::Empty;
    else if (!state.ventChanneling)
        state.ventStartMs = getMSTime();
    state.ventChanneling = channeling;

    TickHodirsFury(state, botAI, bot);

    ObjectGuid pursued;
    if (Group* group = bot->GetGroup())
    {
        for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
        {
            Player* member = gref->GetSource();
            if (!member || !member->IsAlive())
                continue;

            Unit* base = FlameLeviathanRiddenVehicle(member);
            if (!base)
                continue;

            if (!pursued && base->HasAura(SPELL_FL_PURSUED))
                pursued = base->GetGUID();

            state.frozen[base->GetGUID()] = base->HasUnitState(UNIT_STATE_NOT_MOVE);

            if (state.ventClaimedBy == member->GetGUID() && !FlameLeviathanCrewUsable(member))
                state.ventClaimedBy = ObjectGuid::Empty;
        }
    }

    state.pursuedVehicle = pursued;

    ObjectGuid rammed;
    if (!pursued)
        if (Unit* hull = FlameLeviathanHullOf(boss->GetVictim()))
            rammed = hull->GetGUID();
    state.ramTarget = rammed;

    ElectVentReserve(state, bot, boss);
    OrderFlameLeviathanSiegeEngines(state, bot, boss);

    TickTurrets(state, boss);
    TickSeats(state, bot);
}
}

void FlameLeviathanTick(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (bot && bot->GetMapId() == ULDUAR_MAP_ID)
        TickFlameLeviathan(botAI, bot);
}
}
