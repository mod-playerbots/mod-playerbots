/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanBoarding.h"
#include "EncounterHelpers.h"
#include "FlameLeviathanCrew.h"
#include "Group.h"
#include "MotionMaster.h"
#include "RaidDifficulty.h"
#include "UldScripts.h"
#include "Vehicle.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include <algorithm>
#include <array>
#include <limits>

namespace UldFlameLeviathan
{
namespace
{
constexpr uint32 ULDUAR_FL_PLAN_CACHE_MS = 1000;
constexpr uint32 HULL_SCAN_MS = 1000;
constexpr float HULL_SCAN_SPREAD = 50.0f;
constexpr float HULL_SCAN_RADIUS = 280.0f;

constexpr std::array BOARDING_SEATS = {Seat::SiegeDriver, Seat::DemolisherDriver, Seat::ChopperDriver,
                                       Seat::DemolisherGunner, Seat::SiegeGunner};

enum class SeatRole : uint8
{
    Tank,
    Heal,
    RangedDps,
    Hunter,
    MeleeDps
};

constexpr std::pair<Seat, SeatRole> FIRST_PICKS[] = {
    {Seat::DemolisherGunner, SeatRole::Hunter}, {Seat::SiegeDriver, SeatRole::Tank},
    {Seat::SiegeDriver, SeatRole::MeleeDps},    {Seat::DemolisherDriver, SeatRole::Heal},
    {Seat::ChopperDriver, SeatRole::Heal},      {Seat::SiegeGunner, SeatRole::MeleeDps}};

struct Candidate
{
    ObjectGuid guid;
    SeatRole role;
    Seat seat = Seat::None;
};

struct HullScan
{
    Position centre;
    uint32 phase;
    uint32 atMs;
    bool found;
};

RaidInstanceState<std::vector<HullScan>> hullScans;

bool HullsAbout(Player* bot)
{
    uint32 const now = getMSTime();
    std::vector<HullScan>& scans = hullScans.For(bot->GetInstanceId());
    std::erase_if(scans, [now](HullScan const& scan) { return getMSTimeDiff(scan.atMs, now) >= HULL_SCAN_MS; });
    auto const known = std::ranges::find_if(
        scans,
        [bot](HullScan const& scan)
        { return scan.phase == bot->GetPhaseMask() && bot->GetExactDist2d(scan.centre) <= HULL_SCAN_SPREAD; });
    if (known != scans.end())
        return known->found;

    bool const found =
        !EncounterHelpers::FindCreatureGuidsAround(
             bot, bot->GetPosition(), HULL_SCAN_RADIUS,
             {NPC_SALVAGED_DEMOLISHER, NPC_SALVAGED_SIEGE_ENGINE, NPC_VEHICLE_CHOPPER})
             .empty();
    scans.push_back({bot->GetPosition(), bot->GetPhaseMask(), now, found});
    return found;
}

SeatRole RoleOf(Player* member)
{
    if (PlayerbotAI::IsTank(member, true))
        return SeatRole::Tank;

    if (PlayerbotAI::IsHeal(member, true))
        return SeatRole::Heal;

    if (PlayerbotAI::IsRangedDps(member, true))
        return member->getClass() == CLASS_HUNTER ? SeatRole::Hunter : SeatRole::RangedDps;

    return SeatRole::MeleeDps;
}

int32 SpareGunners(Player* bot)
{
    Group* group = bot->GetGroup();
    return group && IsRaid25Man(bot)
               ? std::clamp(int32(group->GetMembersCount()) - (ULDUAR_FL_SEATS_25 - ULDUAR_FL_SPARE_GUNNERS_25), 0,
                            ULDUAR_FL_SPARE_GUNNERS_25)
               : 0;
}

std::unordered_map<ObjectGuid, Seat> SeatPlan(Player* bot)
{
    int32 const spares = SpareGunners(bot);
    std::unordered_map<Seat, int32> open;
    for (Seat const seat : BOARDING_SEATS)
        open[seat] = IsRaid25Man(bot) ? 5 : 2;
    open[Seat::ChopperPassenger] = spares;

    std::vector<Candidate> onFoot;
    for (Player* member : Raiders(bot))
    {
        Seat const seat = SeatOf(member);
        if (open.contains(seat))
            --open[seat];
        else if (seat == Seat::OnFoot && AiOf(member))
            onFoot.push_back({member->GetGUID(), RoleOf(member)});
    }
    std::ranges::sort(onFoot, {}, [](Candidate const& each) { return each.guid.GetRawValue(); });

    auto const deal = [&](Seat seat, std::optional<SeatRole> role)
    {
        for (Candidate& each : onFoot)
            if (open[seat] > 0 && each.seat == Seat::None && (!role || each.role == *role))
            {
                each.seat = seat;
                --open[seat];
            }
    };
    deal(Seat::DemolisherGunner, SeatRole::RangedDps);
    deal(Seat::ChopperPassenger, SeatRole::RangedDps);
    open[Seat::ChopperDriver] -= spares - std::max(open[Seat::ChopperPassenger], 0);
    for (auto const& [seat, role] : FIRST_PICKS)
        deal(seat, role);
    for (Seat const seat : BOARDING_SEATS)
        deal(seat, std::nullopt);

    std::unordered_map<ObjectGuid, Seat> plan;
    for (Candidate const& each : onFoot)
        plan[each.guid] = each.seat;

    return plan;
}

Seat PlannedSeat(Player* bot)
{
    FlameLeviathanState const* state = StateOf(bot);
    if (!state)
        return Seat::None;

    auto const it = state->plan.find(bot->GetGUID());
    return it != state->plan.end() ? it->second : Seat::None;
}

bool IsChopperDriverPlanned(Player* bot)
{
    FlameLeviathanState const* state = StateOf(bot);
    return state && std::ranges::any_of(state->plan,
                                        [](auto const& each) { return each.second == Seat::ChopperDriver; });
}

bool IsOpenFor(Unit* hull, Seat seat, bool& waiting)
{
    Vehicle* kit = hull->GetVehicleKit();
    if (!kit || (!kit->IsVehicleInUse() && !hull->HasNpcFlag(UNIT_NPC_FLAG_SPELLCLICK)))
        return false;

    uint32 const entry = hull->GetEntry();
    bool const driven = kit->GetPassenger(0) != nullptr;
    switch (seat)
    {
        case Seat::SiegeDriver:
            return entry == NPC_SALVAGED_SIEGE_ENGINE && !driven;
        case Seat::DemolisherDriver:
            return entry == NPC_SALVAGED_DEMOLISHER && !driven;
        case Seat::ChopperDriver:
            return entry == NPC_VEHICLE_CHOPPER && !driven;
        case Seat::ChopperPassenger:
        {
            Player* driver = entry == NPC_VEHICLE_CHOPPER ? PlayerIn(hull, 0) : nullptr;
            return driver && AiOf(driver) && !PassengerOf(hull, ULDUAR_FL_CHOPPER_REAR_SEAT);
        }
        case Seat::SiegeGunner:
        {
            Unit* turret = entry == NPC_SALVAGED_SIEGE_ENGINE ? kit->GetPassenger(7) : nullptr;
            if (!turret || !turret->GetVehicleKit() || turret->GetVehicleKit()->IsVehicleInUse())
                return false;
            break;
        }
        default:
        {
            Unit* gun = entry == NPC_SALVAGED_DEMOLISHER ? GunOf(hull) : nullptr;
            if (!gun || GunHolder(hull))
                return false;
            break;
        }
    }

    waiting = waiting || !driven;
    return driven;
}
}

void DealSeats(FlameLeviathanState& state, Player* bot)
{
    if (SeatOf(bot) != Seat::OnFoot || Engaged(bot))
        return;

    uint32 const now = getMSTime();
    if (state.planMs && getMSTimeDiff(state.planMs, now) < ULDUAR_FL_PLAN_CACHE_MS &&
        state.plan.contains(bot->GetGUID()))
        return;

    state.plan = SeatPlan(bot);
    state.planMs = now;
}

Unit* VehicleToBoard(Player* bot)
{
    if (bot->GetMapId() != ULDUAR_MAP_ID || !bot->IsAlive() || bot->GetVehicle() ||
        bot->HasAura(SPELL_FL_HOOKSHOT_AURA) ||
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == EFFECT_MOTION_TYPE)
        return nullptr;

    std::vector<Unit*> hulls;
    if (HullsAbout(bot))
        hulls = Listed(bot, GuidsFrom(bot, "nearest vehicles far"),
                       {NPC_SALVAGED_DEMOLISHER, NPC_SALVAGED_SIEGE_ENGINE, NPC_VEHICLE_CHOPPER});
    bool const engaged = Engaged(bot);
    if (hulls.empty() && !engaged)
        return nullptr;

    Unit* boss = Boss(bot);
    bool const walledIn = boss && boss->IsInCombat();
    bool waiting = false;
    auto const nearest = [&](Seat seat, float maxDist = std::numeric_limits<float>::max())
    {
        return Lowest(
            hulls,
            [&](Unit* hull)
            {
                return hull->IsAlive() && !hull->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE) &&
                       bot->GetExactDist(hull) <= maxDist &&
                       (!walledIn || InArena(hull->GetPosition(), ULDUAR_FL_ON_FOOT_ARENA_MARGIN)) &&
                       IsOpenFor(hull, seat, waiting) &&
                       !(seat == Seat::DemolisherGunner && IsBarredFromGun(bot, hull));
            },
            [bot](Unit* hull) { return bot->GetExactDist(hull); });
    };

    if (engaged)
    {
        if (Unit* hull = nearest(Seat::DemolisherGunner, ULDUAR_FL_REGUN_RADIUS))
            return hull;

        if (Unit* chopper = PickupChopper(bot))
            return chopper;
    }
    else if (Seat const planned = PlannedSeat(bot); planned != Seat::None)
    {
        Unit* hull = nearest(planned);
        if (hull || waiting || (planned == Seat::ChopperPassenger && IsChopperDriverPlanned(bot)))
            return hull;
    }

    for (Seat const seat : BOARDING_SEATS)
        if (Unit* hull = nearest(seat))
            return hull;

    return nullptr;
}

bool BoardVehicle(RaidWalkAction& act, Player* bot)
{
    Unit* hull = VehicleToBoard(bot);
    if (!hull)
        return false;

    if (bot->GetDistance(hull) > INTERACTION_DISTANCE)
        return act.MoveTo(hull, 0.0f,
                          Engaged(bot) ? MovementPriority::MOVEMENT_COMBAT : MovementPriority::MOVEMENT_NORMAL);

    AiOf(bot)->RemoveShapeshift();
    hull->HandleSpellClick(bot);
    if (!bot->GetVehicle())
        return false;

    WorldPacket packet;
    bot->GetSession()->HandleCancelMountAuraOpcode(packet);
    return true;
}
}
