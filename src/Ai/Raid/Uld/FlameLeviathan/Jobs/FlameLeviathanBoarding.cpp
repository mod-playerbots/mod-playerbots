/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanBoarding.h"

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <unordered_map>
#include <vector>

#include "FlameLeviathanCrew.h"
#include "FlameLeviathanState.h"
#include "Group.h"
#include "MotionMaster.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "Timer.h"
#include "UldScripts.h"
#include "Unit.h"
#include "Vehicle.h"

namespace UldFlameLeviathan
{
namespace
{
constexpr std::array<FlameLeviathanSeat, 5> BOARDING_SEATS = {
    FlameLeviathanSeat::SiegeDriver, FlameLeviathanSeat::DemolisherDriver, FlameLeviathanSeat::ChopperDriver,
    FlameLeviathanSeat::DemolisherGunner, FlameLeviathanSeat::SiegeGunner};

enum class SeatRole : uint8
{
    Tank,
    Heal,
    RangedDps,
    Hunter,
    MeleeDps
};

SeatRole FlameLeviathanSeatRole(Player* member)
{
    if (PlayerbotAI::IsTank(member, true))
        return SeatRole::Tank;

    if (PlayerbotAI::IsHeal(member, true))
        return SeatRole::Heal;

    if (PlayerbotAI::IsRangedDps(member, true))
        return member->getClass() == CLASS_HUNTER ? SeatRole::Hunter : SeatRole::RangedDps;

    return SeatRole::MeleeDps;
}

bool IsBoardingSeat(FlameLeviathanSeat kind)
{
    return std::find(BOARDING_SEATS.begin(), BOARDING_SEATS.end(), kind) != BOARDING_SEATS.end();
}

constexpr uint32 ULDUAR_FL_PLAN_CACHE_MS = 1000;

void FlameLeviathanDealSeats(Player* bot, std::unordered_map<ObjectGuid, FlameLeviathanSeat>& dealt)
{
    dealt.clear();
    Group* group = bot->GetGroup();
    if (!group)
        return;

    int32 const perKind = IsRaid25Man(bot) ? 5 : 2;
    std::array<int32, 10> capacity{};
    for (FlameLeviathanSeat kind : BOARDING_SEATS)
        capacity[static_cast<uint8>(kind)] = perKind;

    std::vector<std::pair<Player*, SeatRole>> open;
    for (GroupReference* gref = group->GetFirstMember(); gref; gref = gref->next())
    {
        Player* member = gref->GetSource();
        FlameLeviathanSeat const kind = FlameLeviathanSeatOf(member);
        if (IsBoardingSeat(kind))
        {
            --capacity[static_cast<uint8>(kind)];
            continue;
        }

        if (kind == FlameLeviathanSeat::OnFoot && GET_PLAYERBOT_AI(member))
            open.emplace_back(member, FlameLeviathanSeatRole(member));
    }

    std::sort(open.begin(), open.end(),
              [](auto const& a, auto const& b) { return a.first->GetGUID() < b.first->GetGUID(); });

    std::vector<FlameLeviathanSeat> plan(open.size(), FlameLeviathanSeat::None);
    auto const take = [&](FlameLeviathanSeat kind, std::optional<SeatRole> role)
    {
        int32& left = capacity[static_cast<uint8>(kind)];
        for (size_t i = 0; i < open.size() && left > 0; ++i)
        {
            if (plan[i] != FlameLeviathanSeat::None || (role && open[i].second != *role))
                continue;

            plan[i] = kind;
            --left;
        }
    };

    take(FlameLeviathanSeat::DemolisherGunner, SeatRole::RangedDps);
    take(FlameLeviathanSeat::DemolisherGunner, SeatRole::Hunter);
    take(FlameLeviathanSeat::SiegeDriver, SeatRole::Tank);
    take(FlameLeviathanSeat::SiegeDriver, SeatRole::MeleeDps);
    take(FlameLeviathanSeat::DemolisherDriver, SeatRole::Heal);
    take(FlameLeviathanSeat::ChopperDriver, SeatRole::Heal);
    take(FlameLeviathanSeat::SiegeGunner, SeatRole::MeleeDps);
    for (FlameLeviathanSeat kind : BOARDING_SEATS)
        take(kind, std::nullopt);

    for (size_t i = 0; i < open.size(); ++i)
        dealt[open[i].first->GetGUID()] = plan[i];
}

FlameLeviathanSeat FlameLeviathanPlannedSeat(Player* bot)
{
    FlameLeviathanState const* state = FlameLeviathanStateOf(bot);
    if (!state)
        return FlameLeviathanSeat::None;

    auto const it = state->plan.find(bot->GetGUID());
    return it != state->plan.end() ? it->second : FlameLeviathanSeat::None;
}

bool FlameLeviathanHullOpenFor(Unit* hull, FlameLeviathanSeat kind, bool& waiting)
{
    Vehicle* kit = hull->GetVehicleKit();
    if (!kit)
        return false;

    if (!kit->IsVehicleInUse() && !hull->HasNpcFlag(UNIT_NPC_FLAG_SPELLCLICK))
        return false;

    uint32 const entry = hull->GetEntry();
    bool const driven = kit->GetPassenger(0) != nullptr;
    switch (kind)
    {
        case FlameLeviathanSeat::SiegeDriver:
            return entry == NPC_SALVAGED_SIEGE_ENGINE && !driven;
        case FlameLeviathanSeat::DemolisherDriver:
            return entry == NPC_SALVAGED_DEMOLISHER && !driven;
        case FlameLeviathanSeat::ChopperDriver:
            return entry == NPC_VEHICLE_CHOPPER && !driven;
        case FlameLeviathanSeat::ChopperPassenger:
            return entry == NPC_VEHICLE_CHOPPER && driven && !kit->GetPassenger(ULDUAR_FL_CHOPPER_REAR_SEAT);
        case FlameLeviathanSeat::SiegeGunner:
        {
            if (entry != NPC_SALVAGED_SIEGE_ENGINE)
                return false;

            Unit* turret = kit->GetPassenger(7);
            Vehicle* turretKit = turret ? turret->GetVehicleKit() : nullptr;
            if (!turretKit || turretKit->IsVehicleInUse())
                return false;

            waiting = waiting || !driven;
            return driven;
        }
        case FlameLeviathanSeat::DemolisherGunner:
        {
            if (entry != NPC_SALVAGED_DEMOLISHER)
                return false;

            Unit* seat = kit->GetPassenger(ULDUAR_FL_DEMOLISHER_GUNNER_SEAT);
            Vehicle* seatKit = seat ? seat->GetVehicleKit() : nullptr;
            if (!seatKit || seatKit->GetPassenger(0) || kit->GetPassenger(ULDUAR_FL_DEMOLISHER_CATAPULT_SEAT))
                return false;

            waiting = waiting || !driven;
            return driven;
        }
        default:
            return false;
    }
}
}

void DealFlameLeviathanSeats(FlameLeviathanState& state, PlayerbotAI* botAI, Player* bot)
{
    if (FlameLeviathanSeatOf(bot) != FlameLeviathanSeat::OnFoot || FlameLeviathanEngaged(botAI))
        return;

    uint32 const now = getMSTime();
    if (!state.planMs || getMSTimeDiff(state.planMs, now) >= ULDUAR_FL_PLAN_CACHE_MS ||
        !state.plan.count(bot->GetGUID()))
    {
        FlameLeviathanDealSeats(bot, state.plan);
        state.planMs = now;
    }
}

Unit* FlameLeviathanVehicleToBoard(PlayerbotAI* botAI)
{
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || bot->GetMapId() != ULDUAR_MAP_ID || !bot->IsAlive() || bot->GetVehicle() ||
        bot->HasAura(SPELL_FL_HOOKSHOT_AURA) ||
        bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == EFFECT_MOTION_TYPE)
        return nullptr;

    std::vector<Unit*> hulls;
    for (ObjectGuid const& guid : botAI->GetAiObjectContext()->GetValue<GuidVector>("nearest vehicles far")->Get())
    {
        Unit* hull = botAI->GetUnit(guid);
        if (!hull || !hull->IsAlive() || hull->HasUnitFlag(UNIT_FLAG_NOT_SELECTABLE))
            continue;

        uint32 const entry = hull->GetEntry();
        if (entry == NPC_SALVAGED_DEMOLISHER || entry == NPC_SALVAGED_SIEGE_ENGINE || entry == NPC_VEHICLE_CHOPPER)
            hulls.push_back(hull);
    }

    auto const nearest = [bot, &hulls](FlameLeviathanSeat kind, float maxDist, bool& waiting) -> Unit*
    {
        Unit* best = nullptr;
        for (Unit* hull : hulls)
        {
            if (bot->GetExactDist(hull) > maxDist || !FlameLeviathanHullOpenFor(hull, kind, waiting) ||
                (kind == FlameLeviathanSeat::DemolisherGunner && FlameLeviathanBarredFromGun(bot, hull)))
                continue;

            if (!best || bot->GetExactDist(hull) < bot->GetExactDist(best))
                best = hull;
        }

        return best;
    };

    if (hulls.empty() && !FlameLeviathanPickupChopper(botAI, bot))
        return nullptr;

    float const anywhere = std::numeric_limits<float>::max();
    bool waiting = false;
    if (FlameLeviathanEngaged(botAI))
    {
        if (Unit* hull = nearest(FlameLeviathanSeat::DemolisherGunner, ULDUAR_FL_REGUN_RADIUS, waiting))
            return hull;

        if (Unit* chopper = FlameLeviathanPickupChopper(botAI, bot))
            return chopper;
    }
    else if (FlameLeviathanSeat const planned = FlameLeviathanPlannedSeat(bot); planned != FlameLeviathanSeat::None)
    {
        if (Unit* hull = nearest(planned, anywhere, waiting))
            return hull;

        if (waiting)
            return nullptr;
    }

    for (FlameLeviathanSeat kind : BOARDING_SEATS)
    {
        bool unused = false;
        if (Unit* hull = nearest(kind, anywhere, unused))
            return hull;
    }

    return nullptr;
}
}
