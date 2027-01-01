/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyMeltdown.h"
#include "EncounterHelpers.h"
#include "IronAssemblyLastRune.h"
#include "IronAssemblyState.h"
#include "IronAssemblyTanks.h"
#include <algorithm>

using namespace EncounterHelpers;

namespace UldIronAssembly
{
namespace
{
Position MeltdownPoint(Player* bot)
{
    IronAssemblyLastRune const* held = HeldRune(bot);
    return held ? held->meltdown
                : HallSpot(ULDUAR_IRON_ASSEMBLY_MELTDOWN_POINT_BEARING, ULDUAR_IRON_ASSEMBLY_MELTDOWN_POINT_RADIUS);
}

bool WillBoost(Player* bot, float walk)
{
    return walk > ULDUAR_IRON_ASSEMBLY_NITRO_MIN_WALK && !bot->HasAura(NITRO_BOOSTS_SPEED_SPELL) &&
           NitroBoostsReady(bot);
}

uint32 WalkMs(Player* bot, float walk)
{
    float const speed = std::max(bot->GetSpeed(MOVE_RUN), 1.0f);
    if (!WillBoost(bot, walk))
        return static_cast<uint32>(walk / speed * IN_MILLISECONDS);

    float const fast = speed * NITRO_BOOSTS_SPEED_FACTOR;
    float const boosted = fast * NITRO_BOOSTS_DURATION_MS / IN_MILLISECONDS;
    if (walk <= boosted)
        return static_cast<uint32>(walk / fast * IN_MILLISECONDS);

    return NITRO_BOOSTS_DURATION_MS + static_cast<uint32>((walk - boosted) / speed * IN_MILLISECONDS);
}

bool ReachesPoint(Player* bot, uint32 leftMs)
{
    return WalkMs(bot, bot->GetExactDist2d(MeltdownPoint(bot))) + ULDUAR_IRON_ASSEMBLY_MELTDOWN_WALK_SLACK_MS <=
           leftMs;
}

MeltdownRole CarrierRole(Player* bot, Unit* steelbreaker, uint32 leftMs)
{
    if (OtherTankOn(steelbreaker, bot))
    {
        if (!MeltdownRunner(bot, steelbreaker) && !ReachesPoint(bot, leftMs))
            return MeltdownRole::Late;

        return bot->GetExactDist2d(MeltdownPoint(bot)) <= ULDUAR_IRON_ASSEMBLY_MELTDOWN_POINT_TOLERANCE
                   ? MeltdownRole::Parked
                   : MeltdownRole::Run;
    }

    return leftMs <= ULDUAR_IRON_ASSEMBLY_MELTDOWN_SWAP_LEAD_MS && TanksOf(bot).size() < 2 ? MeltdownRole::NoPartner
                                                                                         : MeltdownRole::Hold;
}

MeltdownRole DeriveRole(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    if (!view.empowered)
        return MeltdownRole::None;

    Unit* steelbreaker = view.members.steelbreaker;
    if (uint32 const leftMs = PowerLeftMs(bot))
        return CarrierRole(bot, steelbreaker, leftMs);

    Player* holder = AssignedBoss(bot) == steelbreaker ? OtherTankOn(steelbreaker, bot) : nullptr;
    uint32 const holderMs = holder ? PowerLeftMs(holder) : 0;
    return holderMs && holderMs <= ULDUAR_IRON_ASSEMBLY_MELTDOWN_SWAP_LEAD_MS ? MeltdownRole::Taunt
                                                                            : MeltdownRole::None;
}

Player* BlowingCarrier(Player* bot, Unit* steelbreaker)
{
    auto const blowing = [](Player* member)
    {
        uint32 const leftMs = PowerLeftMs(member);
        return leftMs && leftMs <= ULDUAR_IRON_ASSEMBLY_MELTDOWN_STEP_OUT_MS;
    };
    return Once(ViewOf(bot).blowingCarrier, [&] { return NearestTo(steelbreaker, Raid(bot), blowing); });
}
}

MeltdownRole MeltdownRoleOf(Player* bot)
{
    CouncilView& view = ViewOf(bot);
    if (!view.tank || !view.active)
        return MeltdownRole::None;

    return Once(view.meltdownRole, [bot] { return DeriveRole(bot); });
}

bool MeltdownRunner(Player* member, Unit* steelbreaker)
{
    IronAssemblyEncounterState const* state = SwappedOut(member, steelbreaker) ? IronAssemblyStateOf(member) : nullptr;
    return state && state->meltdownRunners.count(member->GetGUID());
}

void UpdateMeltdownRunner(IronAssemblyEncounterState& state, Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    uint32 const leftMs = PowerLeftMs(bot);
    if (!leftMs)
        state.meltdownRunners.erase(bot->GetGUID());
    else if (!state.meltdownRunners.count(bot->GetGUID()) && view.empowered &&
             SwappedOut(bot, view.members.steelbreaker) && ReachesPoint(bot, leftMs))
        state.meltdownRunners.insert(bot->GetGUID());
}

bool RunsOut(Player* bot) { return MeltdownRoleOf(bot) == MeltdownRole::Run; }

bool RunOut(RaidWalkAction& walker, Player* bot)
{
    Position const point = MeltdownPoint(bot);
    std::optional<Position> const step = RouteStep(bot, point);
    if (!step)
        return walker.LetGo();

    BoostWalk(bot, bot->GetExactDist2d(point));
    return MoveExactly(walker, bot, *step, MovementPriority::MOVEMENT_FORCED);
}

bool MeltdownMeleeWindow(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    if (!view.melee || !view.active || !view.empowered)
        return false;

    Unit* steelbreaker = view.members.steelbreaker;
    Player* carrier = BlowingCarrier(bot, steelbreaker);
    return carrier && carrier != bot &&
           carrier->GetExactDist2d(steelbreaker) <
               ULDUAR_IRON_ASSEMBLY_MELTDOWN_CLEARANCE + bot->GetMeleeRange(steelbreaker);
}

std::optional<Position> MeltdownStepOut(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    if (!view.melee)
        return std::nullopt;

    Unit* steelbreaker = view.members.steelbreaker;
    Player* carrier = MeltdownMeleeWindow(bot) ? BlowingCarrier(bot, steelbreaker) : nullptr;
    if (!carrier || bot->GetExactDist(carrier) >= ULDUAR_IRON_ASSEMBLY_MELTDOWN_DANGER_RADIUS)
        return std::nullopt;

    float const inReach = bot->GetMeleeRange(steelbreaker) - 1.0f;
    float const radius =
        std::max(inReach, ULDUAR_IRON_ASSEMBLY_MELTDOWN_CLEARANCE - carrier->GetExactDist2d(steelbreaker));
    float const away = BearingOr(steelbreaker->GetOrientation() + RAID_PI, *carrier, *steelbreaker);
    Position spot = Ahead(*steelbreaker, away, radius);
    IronAssemblyLastRune const* held = HeldRune(bot);
    Position const centre = held ? held->tank : DesignedSpot(steelbreaker);
    if (centre.GetExactDist2d(spot) > ULDUAR_IRON_ASSEMBLY_EMPOWERED_SPREAD_RING_RADIUS)
    {
        float const floorZ = spot.GetPositionZ();
        spot = Toward(centre, spot, ULDUAR_IRON_ASSEMBLY_EMPOWERED_SPREAD_RING_RADIUS);
        spot.m_positionZ = floorZ;
    }

    return spot;
}

bool StepOut(RaidWalkAction& walker, Player* bot)
{
    std::optional<Position> const spot = MeltdownStepOut(bot);
    return spot ? WalkRoute(walker, bot, *spot, MovementPriority::MOVEMENT_FORCED) : walker.LetGo();
}

void BoostWalk(Player* bot, float walk)
{
    if (!WillBoost(bot, walk))
        return;

    bot->CastStop();
    UseNitroBoosts(bot);
}
}
