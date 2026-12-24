/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanCatapult.h"

#include <algorithm>
#include <cmath>
#include <list>
#include <tuple>

#include "Creature.h"
#include "FlameLeviathanRam.h"
#include "Group.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "UldScripts.h"
#include "Unit.h"
#include "Vehicle.h"

namespace UldFlameLeviathan
{
namespace
{
Unit* FlameLeviathanSeatTurret(Unit* seat)
{
    Vehicle* kit = seat && seat->GetEntry() == NPC_FL_SEAT ? seat->GetVehicleKit() : nullptr;
    Unit* turret = kit ? kit->GetPassenger(ULDUAR_FL_SEAT_TURRET) : nullptr;
    return turret && turret->IsAlive() ? turret : nullptr;
}

uint32 FlameLeviathanSeatsNeedingRider(Unit* boss)
{
    Vehicle* kit = boss ? boss->GetVehicleKit() : nullptr;
    if (!kit)
        return 0;

    uint32 needed = 0;
    for (uint8 i = 0; i < ULDUAR_FL_LEVIATHAN_SEATS; ++i)
    {
        Unit* seat = kit->GetPassenger(i);
        Vehicle* seatKit = seat && seat->GetEntry() == NPC_FL_SEAT ? seat->GetVehicleKit() : nullptr;
        if (!seatKit || seatKit->GetPassenger(ULDUAR_FL_SEAT_RIDER) || !seatKit->GetPassenger(ULDUAR_FL_SEAT_DEVICE))
            continue;

        if (FlameLeviathanSeatTurret(seat))
            ++needed;
    }

    return needed;
}

Unit* FlameLeviathanBossUnder(Player* rider)
{
    Unit* seat = rider ? rider->GetVehicleBase() : nullptr;
    return seat && seat->GetEntry() == NPC_FL_SEAT ? seat->GetVehicleBase() : nullptr;
}

bool FlameLeviathanStackedDemolisher(Player* gunner, Unit* demolisher)
{
    std::list<Creature*> nearby;
    gunner->GetCreatureListWithEntryInGrid(nearby, NPC_SALVAGED_DEMOLISHER, ULDUAR_FL_CATAPULT_STACK_YD);
    return std::any_of(nearby.begin(), nearby.end(), [gunner, demolisher](Creature* other)
                       {
                           return other != demolisher && other->IsAlive() &&
                                  gunner->GetExactDist2d(other) <= ULDUAR_FL_CATAPULT_STACK_YD;
                       });
}

bool FlameLeviathanCatapultReady(Player* member, Unit* boss)
{
    if (FlameLeviathanSeatOf(member) != FlameLeviathanSeat::DemolisherGunner || !FlameLeviathanCanRide(member))
        return false;

    if (member->GetSpellHistory()->HasCooldown(SPELL_FL_LOAD_INTO_CATAPULT))
        return false;

    Unit* demolisher = FlameLeviathanRiddenVehicle(member);
    if (!demolisher || demolisher->GetEntry() != NPC_SALVAGED_DEMOLISHER || FlameLeviathanCatapultPassenger(demolisher))
        return false;

    if (!FlameLeviathanCrewUsable(member) || FlameLeviathanIsPursued(member) || FlameLeviathanIsRamTarget(member))
        return false;

    Player* driver = FlameLeviathanSeatedPlayer(demolisher, 0);
    if (!driver || !FlameLeviathanCrewUsable(driver))
        return false;

    return demolisher->GetExactDist2d(boss) <= ULDUAR_FL_THROW_MAX_RANGE + ULDUAR_FL_ARRIVE_TOLERANCE &&
           !FlameLeviathanStackedDemolisher(member, demolisher);
}

std::tuple<uint32, uint32, ObjectGuid> FlameLeviathanTurnKey(FlameLeviathanState const& state, Player* member)
{
    Unit* demolisher = FlameLeviathanRiddenVehicle(member);
    ObjectGuid const guid = demolisher ? demolisher->GetGUID() : ObjectGuid::Empty;
    auto const sends = state.catapultSends.find(guid);
    auto const last = state.catapultLastSend.find(guid);
    return {sends != state.catapultSends.end() ? sends->second : 0,
            last != state.catapultLastSend.end() ? last->second : 0, member->GetGUID()};
}

uint32 FlameLeviathanRidersAhead(FlameLeviathanState const& state, Player* bot, Unit* boss)
{
    Group* group = bot->GetGroup();
    if (!group)
        return 0;

    auto const mine = FlameLeviathanTurnKey(state, bot);
    uint32 ahead = 0;
    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* member = gref->GetSource();
        if (!member || member == bot || !GET_PLAYERBOT_AI(member) || state.seatClaims.count(member->GetGUID()))
            continue;

        if (FlameLeviathanTurnKey(state, member) < mine && FlameLeviathanCatapultReady(member, boss))
            ++ahead;
    }

    return ahead;
}
}

void TickTurrets(FlameLeviathanState& state, Unit* boss)
{
    uint32 mask = 0;
    uint32 riders = 0;
    if (Vehicle* kit = boss->GetVehicleKit())
    {
        for (uint8 i = 0; i < ULDUAR_FL_LEVIATHAN_SEATS; ++i)
        {
            Unit* seat = kit->GetPassenger(i);
            Vehicle* seatKit = seat && seat->GetEntry() == NPC_FL_SEAT ? seat->GetVehicleKit() : nullptr;
            if (!seatKit)
                continue;

            if (seatKit->GetPassenger(ULDUAR_FL_SEAT_RIDER))
                ++riders;

            if (FlameLeviathanSeatTurret(seat))
                mask |= 1u << i;
        }
    }

    bool const down = FlameLeviathanShutdown(boss);
    state.shutdown = down;
    state.riders = riders;

    uint32 live = 0;
    for (uint32 bits = mask; bits; bits &= bits - 1)
        ++live;

    state.shutdownSoon = !down && riders > 0 && live <= 1;
}

bool FlameLeviathanShutdownSoon(Player* bot)
{
    FlameLeviathanState const* state = bot ? FlameLeviathanStateOf(bot) : nullptr;
    return state && state->shutdownSoon;
}

FlameLeviathanCatapultCall FlameLeviathanCatapultTurn(PlayerbotAI* botAI, Player* bot)
{
    Unit* boss = FlameLeviathanBoss(botAI);
    if (!boss || !boss->IsInCombat() || FlameLeviathanShutdown(boss) || !FlameLeviathanCatapultReady(bot, boss))
        return FlameLeviathanCatapultCall::No;

    FlameLeviathanState const* state = FlameLeviathanStateOf(bot);
    if (!state)
        return FlameLeviathanCatapultCall::No;

    if (state->seatClaims.count(bot->GetGUID()))
        return FlameLeviathanCatapultCall::Go;

    uint32 const cap = IsRaid25Man(bot) ? ULDUAR_FL_RIDER_CAP_25 : ULDUAR_FL_RIDER_CAP_10;
    uint32 const claims = static_cast<uint32>(state->seatClaims.size());
    uint32 const needed = FlameLeviathanSeatsNeedingRider(boss);
    if (state->shutdownSoon || state->riders + claims >= cap || needed <= claims)
        return FlameLeviathanCatapultCall::No;

    uint32 const open = std::min(cap - state->riders - claims, needed - claims);
    return FlameLeviathanRidersAhead(*state, bot, boss) < open ? FlameLeviathanCatapultCall::Go
                                                               : FlameLeviathanCatapultCall::Wait;
}

Position FlameLeviathanThrowAim(Unit* boss)
{
    if (!boss->isMoving() || boss->HasUnitState(UNIT_STATE_STUNNED))
        return boss->GetPosition();

    float const lead = boss->GetSpeed(MOVE_RUN) * ULDUAR_FL_THROW_LEAD_S;
    return Position(boss->GetPositionX() + std::cos(boss->GetOrientation()) * lead,
                    boss->GetPositionY() + std::sin(boss->GetOrientation()) * lead, boss->GetPositionZ());
}

Unit* FlameLeviathanRiderTurret(Player* bot)
{
    Unit* boss = FlameLeviathanBossUnder(bot);
    Vehicle* kit = boss ? boss->GetVehicleKit() : nullptr;
    if (!kit)
        return nullptr;

    Unit* best = nullptr;
    for (uint8 i = 0; i < ULDUAR_FL_LEVIATHAN_SEATS; ++i)
    {
        Unit* turret = FlameLeviathanSeatTurret(kit->GetPassenger(i));
        if (!turret || turret->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) || !bot->IsValidAttackTarget(turret))
            continue;

        if (!best || bot->GetExactDistSq(turret) < bot->GetExactDistSq(best))
            best = turret;
    }

    return best;
}

bool FlameLeviathanRiderStranded(Player* bot)
{
    Unit* boss = FlameLeviathanBossUnder(bot);
    Vehicle* kit = boss ? boss->GetVehicleKit() : nullptr;
    if (!kit || bot->HasAura(SPELL_FL_HOOKSHOT_AURA) || FlameLeviathanRiderTurret(bot))
        return false;

    bool turretLeft = false;
    uint32 riders = 0;
    Player* leaver = nullptr;
    for (uint8 i = 0; i < ULDUAR_FL_LEVIATHAN_SEATS; ++i)
    {
        Unit* seat = kit->GetPassenger(i);
        if (FlameLeviathanSeatTurret(seat))
            turretLeft = true;

        Vehicle* seatKit = seat && seat->GetEntry() == NPC_FL_SEAT ? seat->GetVehicleKit() : nullptr;
        Unit* passenger = seatKit ? seatKit->GetPassenger(ULDUAR_FL_SEAT_RIDER) : nullptr;
        Player* rider = passenger ? passenger->ToPlayer() : nullptr;
        if (!rider)
            continue;

        ++riders;
        if (GET_PLAYERBOT_AI(rider) && (!leaver || rider->GetGUID() < leaver->GetGUID()))
            leaver = rider;
    }

    uint32 const cap = IsRaid25Man(bot) ? ULDUAR_FL_RIDER_CAP_25 : ULDUAR_FL_RIDER_CAP_10;
    return turretLeft && riders >= cap && leaver == bot;
}
}
