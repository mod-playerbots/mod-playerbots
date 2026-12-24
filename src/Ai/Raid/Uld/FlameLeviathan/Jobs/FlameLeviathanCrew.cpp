/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanCrew.h"

#include <algorithm>
#include <vector>

#include "Creature.h"
#include "Group.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Timer.h"
#include "UldScripts.h"
#include "Unit.h"
#include "Vehicle.h"

namespace UldFlameLeviathan
{
namespace
{
bool FlameLeviathanOnFootInArena(Player* member)
{
    return FlameLeviathanSeatOf(member) == FlameLeviathanSeat::OnFoot && !member->HasAura(SPELL_FL_HOOKSHOT_AURA) &&
           FlameLeviathanInArena(member->GetPosition(), ULDUAR_FL_ON_FOOT_ARENA_MARGIN);
}

bool FlameLeviathanPickupValid(Player* bot, ObjectGuid chopperGuid, Creature*& hull)
{
    hull = bot->GetMap() ? bot->GetMap()->GetCreature(chopperGuid) : nullptr;
    if (!hull || !hull->IsAlive() || hull->GetEntry() != NPC_VEHICLE_CHOPPER)
        return false;

    Player* driver = FlameLeviathanSeatedPlayer(hull, 0);
    Vehicle* kit = hull->GetVehicleKit();
    return driver && GET_PLAYERBOT_AI(driver) && kit && FlameLeviathanCrewUsable(driver) &&
           !kit->GetPassenger(ULDUAR_FL_CHOPPER_REAR_SEAT);
}

ObjectGuid FlameLeviathanGunSeatHolder(Unit* demolisher)
{
    Vehicle* kit = demolisher->GetVehicleKit();
    Unit* seat = kit ? kit->GetPassenger(ULDUAR_FL_DEMOLISHER_GUNNER_SEAT) : nullptr;
    Vehicle* seatKit = seat ? seat->GetVehicleKit() : nullptr;
    if (!seatKit)
        return demolisher->GetGUID();

    if (Unit* gunner = seatKit->GetPassenger(0))
        return gunner->GetGUID();

    Unit* loaded = kit->GetPassenger(ULDUAR_FL_DEMOLISHER_CATAPULT_SEAT);
    return loaded ? loaded->GetGUID() : ObjectGuid::Empty;
}

uint8 FlameLeviathanCrewTier(Player* member)
{
    if (FlameLeviathanCanRide(member))
        return 0;

    return PlayerbotAI::IsRangedDps(member, true) ? 1 : 2;
}

bool FlameLeviathanCanStepOff(Player* member)
{
    Vehicle* vehicle = member->GetVehicle();
    VehicleSeatEntry const* seat = vehicle ? vehicle->GetSeatForPassenger(member) : nullptr;
    return GET_PLAYERBOT_AI(member) && seat && seat->CanEnterOrExit();
}

Player* FlameLeviathanSwapGunner(Unit* demolisher)
{
    Vehicle* kit = demolisher->GetVehicleKit();
    if (!kit || kit->GetPassenger(ULDUAR_FL_DEMOLISHER_CATAPULT_SEAT))
        return nullptr;

    Unit* seat = kit->GetPassenger(ULDUAR_FL_DEMOLISHER_GUNNER_SEAT);
    Vehicle* seatKit = seat ? seat->GetVehicleKit() : nullptr;
    Unit* passenger = seatKit ? seatKit->GetPassenger(0) : nullptr;
    Player* gunner = passenger ? passenger->ToPlayer() : nullptr;
    return gunner && !PlayerbotAI::IsRangedDps(gunner, true) && FlameLeviathanCanStepOff(gunner) ? gunner : nullptr;
}

Unit* FlameLeviathanListed(std::vector<Unit*> const& demolishers, ObjectGuid guid)
{
    auto const it = std::find_if(demolishers.begin(), demolishers.end(),
                                 [guid](Unit* demolisher) { return demolisher->GetGUID() == guid; });
    return it != demolishers.end() ? *it : nullptr;
}

bool FlameLeviathanReserved(FlameLeviathanState const& state, ObjectGuid demolisher)
{
    return std::any_of(state.ferry.begin(), state.ferry.end(),
                       [demolisher](auto const& entry) { return entry.second == demolisher; });
}

void AssignFerries(FlameLeviathanState& state, std::vector<Player*>& passengers, std::vector<Unit*> const& gunnerless,
                   std::vector<Unit*> const& swappable)
{
    std::sort(passengers.begin(), passengers.end(),
              [](Player* a, Player* b)
              {
                  uint8 const tierA = FlameLeviathanCrewTier(a);
                  uint8 const tierB = FlameLeviathanCrewTier(b);
                  return tierA != tierB ? tierA < tierB : a->GetGUID() < b->GetGUID();
              });

    std::vector<ObjectGuid> taken;
    auto const open = [&taken](Unit* demolisher)
    { return demolisher && std::find(taken.begin(), taken.end(), demolisher->GetGUID()) == taken.end(); };
    auto const nearest = [&open](Player* passenger, std::vector<Unit*> const& demolishers) -> Unit*
    {
        Unit* best = nullptr;
        for (Unit* demolisher : demolishers)
            if (open(demolisher) &&
                (!best || passenger->GetExactDist2d(demolisher) < passenger->GetExactDist2d(best)))
                best = demolisher;
        return best;
    };

    std::vector<ObjectGuid> aboard;
    for (Player* passenger : passengers)
    {
        ObjectGuid const guid = passenger->GetGUID();
        aboard.push_back(guid);
        bool const rider = FlameLeviathanCanRide(passenger);

        Unit* target = nullptr;
        if (auto const it = state.ferry.find(guid); it != state.ferry.end())
        {
            Unit* kept = FlameLeviathanListed(gunnerless, it->second);
            if (!kept && rider)
                kept = FlameLeviathanListed(swappable, it->second);
            if (open(kept))
                target = kept;
        }

        if (!target)
            if (auto const it = state.origin.find(guid); it != state.origin.end())
                if (Unit* own = FlameLeviathanListed(gunnerless, it->second); open(own))
                    target = own;

        if (!target)
            target = nearest(passenger, gunnerless);

        if (!target && rider)
            target = nearest(passenger, swappable);

        if (!target)
        {
            state.ferry.erase(guid);
            continue;
        }

        taken.push_back(target->GetGUID());
        state.ferry[guid] = target->GetGUID();
    }

    std::vector<ObjectGuid> landed;
    for (auto const& entry : state.ferry)
        if (std::find(aboard.begin(), aboard.end(), entry.first) == aboard.end())
            landed.push_back(entry.first);

    for (ObjectGuid const& guid : landed)
        state.ferry.erase(guid);
}

void DealDrops(FlameLeviathanState& state, std::vector<Player*> const& passengers, std::vector<Unit*> const& swappable,
               std::vector<Player*>& unserved)
{
    std::vector<ObjectGuid> leave;
    std::vector<Player*> idle;
    for (Player* passenger : passengers)
    {
        auto const it = state.ferry.find(passenger->GetGUID());
        if (it == state.ferry.end())
        {
            if (FlameLeviathanCanStepOff(passenger))
                idle.push_back(passenger);
            continue;
        }

        Unit* demolisher = FlameLeviathanListed(swappable, it->second);
        Unit* chopper = passenger->GetVehicleBase();
        if (demolisher && chopper && chopper->GetExactDist2d(demolisher) <= ULDUAR_FL_FERRY_HOP_DIST)
            if (Player* gunner = FlameLeviathanSwapGunner(demolisher))
                leave.push_back(gunner->GetGUID());
    }

    std::sort(idle.begin(), idle.end(),
              [](Player* a, Player* b)
              {
                  uint8 const tierA = FlameLeviathanCrewTier(a);
                  uint8 const tierB = FlameLeviathanCrewTier(b);
                  return tierA != tierB ? tierA > tierB : a->GetGUID() < b->GetGUID();
              });
    std::sort(unserved.begin(), unserved.end(),
              [](Player* a, Player* b)
              {
                  uint8 const tierA = FlameLeviathanCrewTier(a);
                  uint8 const tierB = FlameLeviathanCrewTier(b);
                  return tierA != tierB ? tierA < tierB : a->GetGUID() < b->GetGUID();
              });

    for (size_t i = 0; i < unserved.size() && i < idle.size(); ++i)
    {
        if (FlameLeviathanCrewTier(idle[i]) < FlameLeviathanCrewTier(unserved[i]))
            break;

        leave.push_back(idle[i]->GetGUID());
    }

    std::vector<ObjectGuid> withdrawn;
    for (ObjectGuid const& guid : state.drop)
        if (std::find(leave.begin(), leave.end(), guid) == leave.end())
            withdrawn.push_back(guid);

    for (ObjectGuid const& guid : withdrawn)
        state.drop.erase(guid);

    for (ObjectGuid const& guid : leave)
        state.drop.insert(guid);
}
}

void TickSeats(FlameLeviathanState& state, Player* bot)
{
    Group* group = bot->GetGroup();
    if (!group)
        return;

    uint32 const now = getMSTime();
    std::vector<Player*> onFoot;
    std::vector<Player*> passengers;
    std::vector<Unit*> choppers;
    std::vector<Unit*> gunnerless;
    std::vector<Unit*> swappable;
    std::vector<ObjectGuid> driven;

    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* member = gref->GetSource();
        if (!member)
            continue;

        ObjectGuid const guid = member->GetGUID();
        FlameLeviathanSeat const kind = FlameLeviathanSeatOf(member);
        if (kind == FlameLeviathanSeat::OnFoot)
        {
            if (state.drop.count(guid))
            {
                state.drop.erase(guid);
                state.yielded.insert(guid);
            }
        }
        else
        {
            state.yielded.erase(guid);
            if (kind == FlameLeviathanSeat::None)
                state.drop.erase(guid);
        }

        if (kind == FlameLeviathanSeat::ChopperPassenger)
            passengers.push_back(member);

        if (kind == FlameLeviathanSeat::Catapult)
            if (Unit* demolisher = member->GetVehicleBase())
                state.origin[guid] = demolisher->GetGUID();

        if (kind == FlameLeviathanSeat::ChopperDriver && FlameLeviathanCrewUsable(member))
            choppers.push_back(member->GetVehicleBase());

        if (kind == FlameLeviathanSeat::DemolisherDriver)
            if (Unit* demolisher = member->GetVehicleBase())
            {
                driven.push_back(demolisher->GetGUID());
                state.gunSeats[demolisher->GetGUID()] = FlameLeviathanGunSeatHolder(demolisher);
                if (FlameLeviathanGunnerless(demolisher))
                    gunnerless.push_back(demolisher);
                else if (FlameLeviathanSwapGunner(demolisher))
                    swappable.push_back(demolisher);
            }

        if (state.seatClaims.count(guid))
        {
            uint32 const age = getMSTimeDiff(state.claimMs[guid], now);
            bool const flying = kind == FlameLeviathanSeat::OnFoot && member->HasAura(SPELL_FL_HOOKSHOT_AURA);
            bool const keep =
                kind == FlameLeviathanSeat::Catapult || flying || age < ULDUAR_FL_SEAT_CLAIM_GRACE_MS;
            if (!keep || age >= ULDUAR_FL_SEAT_CLAIM_MS)
            {
                state.seatClaims.erase(guid);
                state.claimMs.erase(guid);
            }
        }

        if (kind == FlameLeviathanSeat::Catapult && !state.seatClaims.count(guid))
        {
            state.seatClaims.insert(guid);
            state.claimMs[guid] = now;
        }

        if (FlameLeviathanOnFootInArena(member) && !state.seatClaims.count(guid))
            onFoot.push_back(member);
        else if (state.pickup.count(guid))
        {
            state.pickup.erase(guid);
            state.pickupMs.erase(guid);
        }
    }

    std::vector<ObjectGuid> undriven;
    for (auto const& seat : state.gunSeats)
        if (std::find(driven.begin(), driven.end(), seat.first) == driven.end())
            undriven.push_back(seat.first);

    for (ObjectGuid const& demolisher : undriven)
        state.gunSeats.erase(demolisher);

    AssignFerries(state, passengers, gunnerless, swappable);

    std::sort(onFoot.begin(), onFoot.end(),
              [&state](Player* a, Player* b)
              {
                  bool const yieldedA = state.yielded.count(a->GetGUID());
                  bool const yieldedB = state.yielded.count(b->GetGUID());
                  return yieldedA != yieldedB ? yieldedB : a->GetGUID() < b->GetGUID();
              });

    std::vector<ObjectGuid> taken;
    std::vector<Player*> unassigned;
    std::vector<Player*> unserved;
    for (Player* member : onFoot)
    {
        ObjectGuid const guid = member->GetGUID();
        bool const yielded = state.yielded.count(guid);
        bool const regun = std::any_of(gunnerless.begin(), gunnerless.end(), [&state, member, yielded](Unit* demolisher)
                                       {
                                           return member->GetExactDist2d(demolisher) <= ULDUAR_FL_REGUN_RADIUS &&
                                                  !(yielded && FlameLeviathanReserved(state, demolisher->GetGUID()));
                                       });

        auto const it = state.pickup.find(guid);
        Creature* hull = nullptr;
        bool const keep = !regun && it != state.pickup.end() && FlameLeviathanPickupValid(member, it->second, hull) &&
                          std::find(taken.begin(), taken.end(), it->second) == taken.end() &&
                          getMSTimeDiff(state.pickupMs[guid], now) < ULDUAR_FL_PICKUP_TIMEOUT_MS;
        if (keep)
        {
            taken.push_back(it->second);
            continue;
        }

        if (it != state.pickup.end())
        {
            state.pickup.erase(guid);
            state.pickupMs.erase(guid);
        }

        if (!regun)
            unassigned.push_back(member);
    }

    for (Player* member : unassigned)
    {
        Unit* best = nullptr;
        for (Unit* chopper : choppers)
        {
            if (!chopper || std::find(taken.begin(), taken.end(), chopper->GetGUID()) != taken.end())
                continue;

            Creature* hull = nullptr;
            if (!FlameLeviathanPickupValid(member, chopper->GetGUID(), hull))
                continue;

            if (!best || member->GetExactDist2d(chopper) < member->GetExactDist2d(best))
                best = chopper;
        }

        if (!best)
        {
            if (!state.yielded.count(member->GetGUID()))
                unserved.push_back(member);
            continue;
        }

        taken.push_back(best->GetGUID());
        state.pickup[member->GetGUID()] = best->GetGUID();
        state.pickupMs[member->GetGUID()] = now;
    }

    DealDrops(state, passengers, swappable, unserved);
}

Unit* FlameLeviathanPickupChopper(PlayerbotAI* /*botAI*/, Player* member)
{
    if (!member)
        return nullptr;

    FlameLeviathanState const* state = FlameLeviathanStateOf(member);
    if (!state)
        return nullptr;

    auto const it = state->pickup.find(member->GetGUID());
    if (it == state->pickup.end())
        return nullptr;

    Creature* hull = nullptr;
    return FlameLeviathanPickupValid(member, it->second, hull) ? hull : nullptr;
}

Player* FlameLeviathanPickupFor(Player* driver)
{
    Unit* chopper = driver && FlameLeviathanIsDriver(driver) ? driver->GetVehicleBase() : nullptr;
    if (!chopper || chopper->GetEntry() != NPC_VEHICLE_CHOPPER)
        return nullptr;

    FlameLeviathanState const* state = FlameLeviathanStateOf(driver);
    if (!state)
        return nullptr;

    for (auto const& [member, hull] : state->pickup)
    {
        if (hull != chopper->GetGUID())
            continue;

        Player* player = ObjectAccessor::GetPlayer(*driver, member);
        if (player && FlameLeviathanSeatOf(player) == FlameLeviathanSeat::OnFoot)
            return player;
    }

    return nullptr;
}

Unit* FlameLeviathanFerryTarget(Player* passenger)
{
    FlameLeviathanState const* state = passenger ? FlameLeviathanStateOf(passenger) : nullptr;
    if (!state)
        return nullptr;

    auto const it = state->ferry.find(passenger->GetGUID());
    if (it == state->ferry.end())
        return nullptr;

    Creature* demolisher = passenger->GetMap()->GetCreature(it->second);
    return demolisher && demolisher->IsAlive() ? demolisher : nullptr;
}

bool FlameLeviathanToldToLeave(Player* member)
{
    FlameLeviathanState const* state = member ? FlameLeviathanStateOf(member) : nullptr;
    return state && state->drop.count(member->GetGUID());
}

bool FlameLeviathanBarredFromGun(Player* member, Unit* demolisher)
{
    FlameLeviathanState const* state = member ? FlameLeviathanStateOf(member) : nullptr;
    return state && demolisher && (state->yielded.count(member->GetGUID()) || state->drop.count(member->GetGUID())) &&
           FlameLeviathanReserved(*state, demolisher->GetGUID());
}
}
