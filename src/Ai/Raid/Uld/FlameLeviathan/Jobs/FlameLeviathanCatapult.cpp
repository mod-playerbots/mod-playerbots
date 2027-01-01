/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanCatapult.h"
#include "Creature.h"
#include "FlameLeviathanFuel.h"
#include "FlameLeviathanRam.h"
#include "RaidDifficulty.h"
#include "UldScripts.h"
#include <algorithm>
#include <list>
#include <tuple>

namespace UldFlameLeviathan
{
namespace
{
std::vector<Unit*> SeatsOn(Unit* boss)
{
    std::vector<Unit*> seats;
    for (uint8 i = 0; i < ULDUAR_FL_LEVIATHAN_SEATS; ++i)
    {
        Unit* seat = PassengerOf(boss, i);
        seats.push_back(seat && seat->GetEntry() == NPC_FL_SEAT ? seat : nullptr);
    }
    return seats;
}

Unit* LiveTurret(Unit* seat)
{
    Unit* turret = PassengerOf(seat, ULDUAR_FL_SEAT_TURRET);
    return turret && turret->IsAlive() ? turret : nullptr;
}

bool WantsRider(Unit* seat)
{
    return LiveTurret(seat) && !PassengerOf(seat, ULDUAR_FL_SEAT_RIDER) && PassengerOf(seat, ULDUAR_FL_SEAT_DEVICE);
}

bool IsStacked(Player* gunner, Unit* demolisher)
{
    std::list<Creature*> nearby;
    gunner->GetCreatureListWithEntryInGrid(nearby, NPC_SALVAGED_DEMOLISHER, ULDUAR_FL_CATAPULT_STACK_YD);
    return std::ranges::any_of(nearby, [&](Creature* other)
                               {
                                   return other != demolisher && other->IsAlive() &&
                                          gunner->GetExactDist2d(other) <= ULDUAR_FL_CATAPULT_STACK_YD;
                               });
}

bool MayRideNext(Player* member)
{
    if (SeatOf(member) != Seat::DemolisherGunner || !CanRide(member) || !IsCrewUsable(member) || IsChased(member))
        return false;

    Unit* demolisher = HullOf(member);
    Player* driver = demolisher->GetEntry() == NPC_SALVAGED_DEMOLISHER ? PlayerIn(demolisher, 0) : nullptr;
    return driver && IsCrewUsable(driver);
}

bool IsCatapultReady(Player* member, Unit* boss)
{
    if (!MayRideNext(member) || member->GetSpellHistory()->HasCooldown(SPELL_FL_LOAD_INTO_CATAPULT))
        return false;

    Unit* demolisher = HullOf(member);
    return !CatapultPassenger(demolisher) &&
           demolisher->GetExactDist2d(boss) <= ULDUAR_FL_THROW_MAX_RANGE + ULDUAR_FL_ARRIVE_TOLERANCE &&
           !IsStacked(member, demolisher);
}

bool HasSpareBeside(FlameLeviathanState const& state, Player* gunner)
{
    Unit* demolisher = HullOf(gunner);
    return std::ranges::any_of(Raiders(gunner), [&](Player* member)
                               {
                                   auto const ferry = state.ferry.find(member->GetGUID());
                                   return ferry != state.ferry.end() && ferry->second == demolisher->GetGUID() &&
                                          SeatOf(member) == Seat::ChopperPassenger && RidesAsSpare(member) &&
                                          member->GetVehicleBase()->GetExactDist2d(demolisher) <=
                                              ULDUAR_FL_FERRY_HOP_DIST;
                               });
}

template <class Counts>
uint32 GunnersAhead(FlameLeviathanState const& state, Player* bot, Counts const& counts)
{
    auto const turn = [&state](Player* member)
    {
        Unit* demolisher = HullOf(member);
        auto const it = state.pull.catapultSends.find(demolisher ? demolisher->GetGUID() : ObjectGuid::Empty);
        FlameLeviathanSends const sends = it != state.pull.catapultSends.end() ? it->second : FlameLeviathanSends();
        return std::tuple(sends.count, sends.last, member->GetGUID());
    };
    return std::ranges::count_if(Raiders(bot), [&, mine = turn(bot)](Player* member)
                                 {
                                     return AiOf(member) && !state.seatClaims.count(member->GetGUID()) &&
                                            turn(member) < mine && counts(member);
                                 });
}

uint32 RiderCap(Player* bot) { return IsRaid25Man(bot) ? ULDUAR_FL_RIDER_CAP_25 : ULDUAR_FL_RIDER_CAP_10; }

uint32 OpenSlots(FlameLeviathanState const& state, Player* bot, Unit* boss)
{
    uint32 const cap = RiderCap(bot);
    uint32 const claims = static_cast<uint32>(state.seatClaims.size());
    uint32 const needed = static_cast<uint32>(std::ranges::count_if(SeatsOn(boss), WantsRider));
    if (IsShutdown(boss) || state.pull.shutdownSoon || state.pull.riders + claims >= cap || needed <= claims)
        return 0;

    return std::min(cap - state.pull.riders - claims, needed - claims);
}

bool IsStranded(Player* bot, Unit* boss)
{
    std::vector<Unit*> const seats = SeatsOn(boss);
    if (bot->HasAura(SPELL_FL_HOOKSHOT_AURA) || std::ranges::none_of(seats, LiveTurret))
        return false;

    std::vector<Player*> riders;
    for (Unit* seat : seats)
        if (Player* rider = PlayerIn(seat, ULDUAR_FL_SEAT_RIDER))
            riders.push_back(rider);

    return riders.size() >= RiderCap(bot) &&
           Lowest(riders, [](Player* rider) { return AiOf(rider) != nullptr; },
                  [](Player* rider) { return rider->GetGUID(); }) == bot;
}
}

bool IsNextToThrow(FlameLeviathanState const& state, Player* gunner)
{
    return AiOf(gunner) && MayRideNext(gunner) && GunnersAhead(state, gunner, MayRideNext) < RiderCap(gunner);
}

void TickTurrets(FlameLeviathanState& state, Unit* boss)
{
    std::vector<Unit*> const seats = SeatsOn(boss);
    state.shutdown = IsShutdown(boss);
    state.pull.riders = static_cast<uint32>(
        std::ranges::count_if(seats, [](Unit* seat) { return PassengerOf(seat, ULDUAR_FL_SEAT_RIDER) != nullptr; }));
    state.pull.shutdownSoon = !IsShutdown(boss) && state.pull.riders && std::ranges::count_if(seats, LiveTurret) <= 1;
}

void TickCatapultSlots(FlameLeviathanState& state, Player* bot, Unit* boss)
{
    uint32 const slots = OpenSlots(state, bot, boss);
    state.catapultSlots = slots;
    if (!slots)
        state.pull.catapultOpenMs = 0;
    else if (!state.pull.catapultOpenMs)
        state.pull.catapultOpenMs = getMSTime();
}

CatapultCall CatapultTurn(Player* bot)
{
    Unit* boss = Boss(bot);
    FlameLeviathanState const* state = StateOf(bot);
    if (!boss || !boss->IsInCombat() || !state || IsShutdown(boss) || !IsCatapultReady(bot, boss))
        return CatapultCall::No;

    if (state->seatClaims.count(bot->GetGUID()))
        return CatapultCall::Go;

    uint32 const openMs = state->pull.catapultOpenMs;
    bool const anyFuel = openMs && getMSTimeDiff(openMs, getMSTime()) >= ULDUAR_FL_CATAPULT_FUEL_WAIT_MS;
    auto const maySend = [&](Player* member)
    { return anyFuel || IsFuelledForThrow(HullOf(member)) || HasSpareBeside(*state, member); };
    uint32 const open = OpenSlots(*state, bot, boss);
    if (!open || !maySend(bot))
        return CatapultCall::No;

    uint32 const ahead = GunnersAhead(*state, bot, [&](Player* member)
                                      { return IsCatapultReady(member, boss) && maySend(member); });
    return ahead < open ? CatapultCall::Go : CatapultCall::Wait;
}

Position ThrowAim(Unit* boss)
{
    bool const walks = boss->isMoving() && !boss->HasUnitState(UNIT_STATE_STUNNED);
    return SpotAt(*boss, boss->GetOrientation(), walks ? boss->GetSpeed(MOVE_RUN) * ULDUAR_FL_THROW_LEAD_S : 0.0f);
}

bool FightTurrets(RaidTankAction& act, Player* bot)
{
    Unit* boss = SeatOf(bot) == Seat::LeviathanSeat ? bot->GetVehicleBase()->GetVehicleBase() : nullptr;
    if (!boss)
        return false;

    if (IsShutdown(boss) || !boss->IsAlive() || !boss->IsInCombat())
        return LeaveVehicle(bot);

    std::vector<Unit*> turrets;
    for (Unit* seat : SeatsOn(boss))
        turrets.push_back(LiveTurret(seat));

    Unit* turret = Lowest(
        turrets,
        [bot](Unit* each)
        { return each && !each->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) && bot->IsValidAttackTarget(each); },
        [bot](Unit* each) { return bot->GetExactDistSq(each); });
    return turret ? act.Attack(turret) : IsStranded(bot, boss) && LeaveVehicle(bot);
}
}
