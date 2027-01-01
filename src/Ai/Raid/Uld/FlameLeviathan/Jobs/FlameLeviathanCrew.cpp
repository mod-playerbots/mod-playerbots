/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanCrew.h"
#include "Creature.h"
#include "FlameLeviathanCatapult.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "RaidDifficulty.h"
#include "UldScripts.h"
#include "Vehicle.h"
#include <algorithm>
#include <tuple>

namespace UldFlameLeviathan
{
namespace
{
struct Crews
{
    std::vector<Player*> onFoot;
    std::vector<Player*> passengers;
    std::vector<Unit*> choppers;
    std::vector<Unit*> gunnerless;
    std::vector<Unit*> swappable;
    std::vector<Unit*> nextToThrow;
};

ObjectGuid GuidOf(ObjectGuid const& guid) { return guid; }

template <class Entry>
ObjectGuid GuidOf(Entry const& entry)
{
    return entry.first;
}

template <class Held>
void EraseAllBut(Held& held, std::vector<ObjectGuid> const& kept)
{
    std::vector<ObjectGuid> gone;
    for (auto const& entry : held)
        if (!Has(kept, GuidOf(entry)))
            gone.push_back(GuidOf(entry));

    for (ObjectGuid const& guid : gone)
        held.erase(guid);
}

Unit* PickupHull(Player* member, ObjectGuid chopperGuid)
{
    Creature* chopper = member->GetMap()->GetCreature(chopperGuid);
    Player* driver = chopper && chopper->IsAlive() && chopper->GetEntry() == NPC_VEHICLE_CHOPPER
                         ? PlayerIn(chopper, 0)
                         : nullptr;
    return driver && AiOf(driver) && IsCrewUsable(driver) && !PassengerOf(chopper, ULDUAR_FL_CHOPPER_REAR_SEAT)
               ? chopper
               : nullptr;
}

int32 CrewTier(Player* member)
{
    if (CanRide(member))
        return 0;

    return PlayerbotAI::IsRangedDps(member, true) ? 1 : 2;
}

bool CanStepOff(Player* member)
{
    Vehicle* vehicle = member->GetVehicle();
    VehicleSeatEntry const* seat = vehicle ? vehicle->GetSeatForPassenger(member) : nullptr;
    return AiOf(member) && seat && seat->CanEnterOrExit();
}

Player* SwapGunner(Unit* demolisher)
{
    Player* gunner = PlayerIn(GunOf(demolisher), 0);
    return gunner && !PlayerbotAI::IsRangedDps(gunner, true) && CanStepOff(gunner) ? gunner : nullptr;
}

Unit* WithGuid(std::vector<Unit*> const& hulls, ObjectGuid guid)
{
    auto const it = std::ranges::find_if(hulls, [guid](Unit* hull) { return hull->GetGUID() == guid; });
    return it != hulls.end() ? *it : nullptr;
}

bool IsReserved(FlameLeviathanState const& state, ObjectGuid demolisher)
{
    return std::ranges::any_of(state.ferry, [demolisher](auto const& entry) { return entry.second == demolisher; });
}

void EndPickup(FlameLeviathanState& state, ObjectGuid guid)
{
    state.pickup.erase(guid);
    state.pull.pickupMs.erase(guid);
}

void TickClaim(FlameLeviathanState& state, Player* member, Seat seat)
{
    ObjectGuid const guid = member->GetGUID();
    uint32 const now = getMSTime();
    if (state.seatClaims.count(guid))
    {
        uint32 const age = getMSTimeDiff(state.pull.claimMs[guid], now);
        bool const keep = seat == Seat::Catapult ||
                          (seat == Seat::OnFoot && member->HasAura(SPELL_FL_HOOKSHOT_AURA)) ||
                          (seat != Seat::LeviathanSeat && age < ULDUAR_FL_SEAT_CLAIM_GRACE_MS);
        if (!keep || age >= ULDUAR_FL_SEAT_CLAIM_MS)
        {
            state.seatClaims.erase(guid);
            state.pull.claimMs.erase(guid);
        }
    }

    if (seat == Seat::Catapult && !state.seatClaims.count(guid))
    {
        state.seatClaims.insert(guid);
        state.pull.claimMs[guid] = now;
    }
}

void TickMember(FlameLeviathanState& state, Crews& crews, Player* member)
{
    ObjectGuid const guid = member->GetGUID();
    Seat const seat = SeatOf(member);
    if (seat != Seat::OnFoot)
        state.yielded.erase(guid);
    else if (state.drop.erase(guid))
        state.yielded.insert(guid);

    if (seat == Seat::None)
        state.drop.erase(guid);

    Unit* base = member->GetVehicleBase();
    if (seat == Seat::ChopperPassenger)
        crews.passengers.push_back(member);
    else if (seat == Seat::Catapult)
        state.origin[guid] = base->GetGUID();
    else if (seat == Seat::ChopperDriver && IsCrewUsable(member))
        crews.choppers.push_back(base);
    else if (seat == Seat::DemolisherDriver)
    {
        if (IsGunnerless(base))
        {
            crews.gunnerless.push_back(base);
            if (IsRaid25Man(member))
                state.pull.gunOpenMs.try_emplace(base->GetGUID(), getMSTime());
        }
        else
        {
            state.pull.gunOpenMs.erase(base->GetGUID());
            if (SwapGunner(base))
                crews.swappable.push_back(base);
            else if (Player* gunner = IsRaid25Man(member) ? PlayerIn(GunOf(base), 0) : nullptr;
                     gunner && IsNextToThrow(state, gunner))
                crews.nextToThrow.push_back(base);
        }
    }

    TickClaim(state, member, seat);

    if (seat == Seat::OnFoot && !member->HasAura(SPELL_FL_HOOKSHOT_AURA) &&
        InArena(member->GetPosition(), ULDUAR_FL_ON_FOOT_ARENA_MARGIN) && !state.seatClaims.count(guid))
        crews.onFoot.push_back(member);
    else
        EndPickup(state, guid);
}

bool IsLeftOpen(FlameLeviathanState const& state, Player* passenger, Unit* demolisher)
{
    auto const open = state.pull.gunOpenMs.find(demolisher->GetGUID());
    return !AiOf(passenger) && open != state.pull.gunOpenMs.end() &&
           getMSTimeDiff(open->second, getMSTime()) >= ULDUAR_FL_PLAYER_REGUN_MS;
}

void AssignFerries(FlameLeviathanState& state, Crews& crews)
{
    std::ranges::sort(crews.passengers, {}, [&](Player* passenger)
                      {
                          auto const ferry = state.ferry.find(passenger->GetGUID());
                          bool const waits = ferry == state.ferry.end() || !WithGuid(crews.gunnerless, ferry->second);
                          return std::tuple(CrewTier(passenger), waits, passenger->GetGUID().GetRawValue());
                      });

    std::vector<ObjectGuid> taken;
    std::vector<ObjectGuid> served;
    for (Player* passenger : crews.passengers)
    {
        ObjectGuid const guid = passenger->GetGUID();
        bool const rider = CanRide(passenger);
        auto const open = [&taken](Unit* demolisher)
        { return demolisher && !Has(taken, demolisher->GetGUID()) ? demolisher : nullptr; };
        auto const nearest = [&](std::vector<Unit*> const& hulls)
        { return Lowest(hulls, open, [passenger](Unit* hull) { return passenger->GetExactDist2d(hull); }); };

        auto const ferry = state.ferry.find(guid);
        auto const origin = state.origin.find(guid);
        Unit* target = nullptr;
        if (ferry != state.ferry.end())
        {
            Unit* kept = WithGuid(crews.gunnerless, ferry->second);
            target = open(kept || !rider ? kept : WithGuid(crews.swappable, ferry->second));
        }
        if (!target && origin != state.origin.end())
            target = open(WithGuid(crews.gunnerless, origin->second));
        if (!target)
            target = nearest(crews.gunnerless);
        if (!target && rider)
            target = nearest(crews.swappable);
        if (!target && rider && ferry != state.ferry.end())
            target = open(WithGuid(crews.nextToThrow, ferry->second));
        if (!target && rider)
            target = nearest(crews.nextToThrow);
        if (!target)
            continue;

        served.push_back(guid);
        if (!IsLeftOpen(state, passenger, target))
            taken.push_back(target->GetGUID());
        state.ferry[guid] = target->GetGUID();
    }

    EraseAllBut(state.ferry, served);
}

std::vector<Player*> AssignPickups(FlameLeviathanState& state, Crews& crews)
{
    std::ranges::sort(crews.onFoot, {}, [&state](Player* member)
                      {
                          return std::tuple(state.yielded.count(member->GetGUID()),
                                            IsRaid25Man(member) ? CrewTier(member) : 0,
                                            member->GetGUID().GetRawValue());
                      });

    uint32 const now = getMSTime();
    std::vector<ObjectGuid> taken;
    std::vector<Player*> unassigned;
    for (Player* member : crews.onFoot)
    {
        ObjectGuid const guid = member->GetGUID();
        bool const regun = std::ranges::any_of(
            crews.gunnerless, [&](Unit* demolisher)
            {
                return member->GetExactDist2d(demolisher) <= ULDUAR_FL_REGUN_RADIUS &&
                       !(state.yielded.count(guid) && IsReserved(state, demolisher->GetGUID()));
            });
        auto const pickup = state.pickup.find(guid);
        if (!regun && pickup != state.pickup.end() && PickupHull(member, pickup->second) &&
            !Has(taken, pickup->second) &&
            getMSTimeDiff(state.pull.pickupMs[guid], now) < ULDUAR_FL_PICKUP_TIMEOUT_MS)
        {
            taken.push_back(pickup->second);
            continue;
        }

        EndPickup(state, guid);
        if (!regun)
            unassigned.push_back(member);
    }

    std::vector<Player*> unserved;
    for (Player* member : unassigned)
    {
        Unit* chopper = Lowest(
            crews.choppers,
            [&](Unit* each) { return !Has(taken, each->GetGUID()) && PickupHull(member, each->GetGUID()); },
            [member](Unit* each) { return member->GetExactDist2d(each); });
        if (chopper)
        {
            taken.push_back(chopper->GetGUID());
            state.pickup[member->GetGUID()] = chopper->GetGUID();
            state.pull.pickupMs[member->GetGUID()] = now;
        }
        else if (!state.yielded.count(member->GetGUID()))
            unserved.push_back(member);
    }

    return unserved;
}

void DealDrops(FlameLeviathanState& state, Crews const& crews, std::vector<Player*> unserved)
{
    std::vector<ObjectGuid> leave;
    std::vector<Player*> idle;
    for (Player* passenger : crews.passengers)
    {
        auto const ferry = state.ferry.find(passenger->GetGUID());
        if (ferry == state.ferry.end())
        {
            if (CanStepOff(passenger))
                idle.push_back(passenger);
            continue;
        }

        Unit* demolisher = WithGuid(crews.swappable, ferry->second);
        if (demolisher && passenger->GetVehicleBase()->GetExactDist2d(demolisher) <= ULDUAR_FL_FERRY_HOP_DIST)
            if (Player* gunner = SwapGunner(demolisher))
                leave.push_back(gunner->GetGUID());
    }

    auto const byTier = [](int32 order)
    {
        return [order](Player* member)
        { return std::pair(order * CrewTier(member), member->GetGUID().GetRawValue()); };
    };
    std::ranges::sort(idle, {}, byTier(-1));
    std::ranges::sort(unserved, {}, byTier(1));
    for (std::size_t i = 0; i < std::min(unserved.size(), idle.size()); ++i)
    {
        if (CrewTier(idle[i]) < CrewTier(unserved[i]))
            break;

        leave.push_back(idle[i]->GetGUID());
    }

    EraseAllBut(state.drop, leave);
    for (ObjectGuid const& guid : leave)
        state.drop.insert(guid);
}
}

void TickSeats(FlameLeviathanState& state, Player* bot)
{
    if (!bot->GetGroup())
        return;

    Crews crews;
    for (Player* member : Raiders(bot))
        TickMember(state, crews, member);

    AssignFerries(state, crews);
    std::vector<Player*> const unserved = AssignPickups(state, crews);
    DealDrops(state, crews, unserved);
}

Unit* PickupChopper(Player* member)
{
    FlameLeviathanState const* state = StateOf(member);
    if (!state)
        return nullptr;

    auto const pickup = state->pickup.find(member->GetGUID());
    return pickup != state->pickup.end() ? PickupHull(member, pickup->second) : nullptr;
}

Player* PickupFor(Player* driver)
{
    Unit* chopper = DrivenHull(driver, NPC_VEHICLE_CHOPPER);
    FlameLeviathanState const* state = chopper ? StateOf(driver) : nullptr;
    if (!state)
        return nullptr;

    for (auto const& [member, hull] : state->pickup)
        if (Player* player = hull == chopper->GetGUID() ? ObjectAccessor::GetPlayer(*driver, member) : nullptr;
            SeatOf(player) == Seat::OnFoot)
            return player;

    return nullptr;
}

Unit* FerryTarget(Player* passenger)
{
    FlameLeviathanState const* state = StateOf(passenger);
    if (!state)
        return nullptr;

    auto const ferry = state->ferry.find(passenger->GetGUID());
    Creature* demolisher = ferry != state->ferry.end() ? passenger->GetMap()->GetCreature(ferry->second) : nullptr;
    return demolisher && demolisher->IsAlive() ? demolisher : nullptr;
}

bool IsToldToLeave(Player* bot)
{
    FlameLeviathanState const* state = StateOf(bot);
    return state && state->drop.count(bot->GetGUID());
}

bool IsBarredFromGun(Player* bot, Unit* demolisher)
{
    FlameLeviathanState const* state = StateOf(bot);
    return state && (state->yielded.count(bot->GetGUID()) || state->drop.count(bot->GetGUID())) &&
           IsReserved(*state, demolisher->GetGUID());
}
}
