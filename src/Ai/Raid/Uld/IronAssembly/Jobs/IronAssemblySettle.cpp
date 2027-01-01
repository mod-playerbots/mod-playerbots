/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblySettle.h"
#include "IronAssemblyFocus.h"
#include "IronAssemblyStands.h"
#include "IronAssemblyState.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Timer.h"
#include <algorithm>

namespace UldIronAssembly
{
namespace
{
constexpr uint32 STAND_STALE_MS = 1000;
constexpr uint32 STAND_RETRY_MS = 500;

enum class StandFit : uint8
{
    Stay,
    Keep,
    Reach,
    Best,
};

struct ReachOf
{
    Unit* unit;
    float yards;
};

bool Picking(StandFit fit) { return fit == StandFit::Reach || fit == StandFit::Best; }

float StandSlack(StandFit fit) { return Picking(fit) ? ULDUAR_IRON_ASSEMBLY_STAND_REACH_SLACK : 0.0f; }

float RuneOfDeathGap(StandFit fit)
{
    if (Picking(fit))
        return ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_CLEARANCE;

    return fit == StandFit::Stay ? ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_DANGER_RADIUS
                                 : ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS;
}

bool SeenFrom(Player* bot, Unit* unit, Position const& place)
{
    return unit->IsWithinLOS(place.GetPositionX(), place.GetPositionY(),
                             place.GetPositionZ() + bot->GetCollisionHeight() - unit->GetCollisionHeight());
}

template <class Fits>
bool Sweep(Player* bot, Position const& prefer, StandFit fit, Fits const& fits, Position& goal)
{
    Position const here(bot->GetPositionX(), bot->GetPositionY(), ULDUAR_IRON_ASSEMBLY_ANCHOR.GetPositionZ());
    float const step = ULDUAR_IRON_ASSEMBLY_ESCAPE_SWEEP_STEP;
    for (float walk = step; walk <= ULDUAR_IRON_ASSEMBLY_STAND_SEARCH_RADIUS; walk += step)
    {
        std::optional<float> best;
        for (float bearing = 0.0f; bearing < 2.0f * RAID_PI; bearing += ULDUAR_IRON_ASSEMBLY_ESCAPE_SWEEP_ANGLE_STEP)
        {
            Position const place = Ahead(here, bearing, walk);
            float const toPrefer = place.GetExactDist2d(prefer);
            if ((best && toPrefer >= *best) ||
                place.GetExactDist2d(ULDUAR_IRON_ASSEMBLY_ANCHOR) > ULDUAR_IRON_ASSEMBLY_STAND_MAX_FROM_ANCHOR ||
                !fits(place, fit) || !OnFloor(bot, place))
                continue;

            goal = place;
            best = toPrefer;
        }

        if (best)
            return true;
    }

    return false;
}

template <class Fits>
IronAssemblyStand const& Settle(Player* bot, IronAssemblyStand& stand, Position const& prefer, Fits const& fits)
{
    uint32 const now = getMSTime();
    if (getMSTimeDiff(stand.atMs, now) > STAND_STALE_MS)
        stand.state = IronAssemblyStandState::Hold;

    stand.atMs = now;
    Position const here = bot->GetPosition();
    if (stand.state == IronAssemblyStandState::Walk &&
        here.GetExactDist2d(stand.goal) > ULDUAR_IRON_ASSEMBLY_STAND_TOLERANCE && !fits(here, StandFit::Reach) &&
        fits(stand.goal, StandFit::Keep))
        return stand;

    if (fits(here, StandFit::Stay))
        stand.state = IronAssemblyStandState::Hold;
    else if (stand.state != IronAssemblyStandState::Nowhere || getMSTimeDiff(stand.sweptAtMs, now) > STAND_RETRY_MS)
    {
        stand.sweptAtMs = now;
        stand.state = Sweep(bot, prefer, StandFit::Best, fits, stand.goal) ||
                              Sweep(bot, prefer, StandFit::Reach, fits, stand.goal)
                          ? IronAssemblyStandState::Walk
                          : IronAssemblyStandState::Nowhere;
    }

    return stand;
}

std::vector<ReachOf> ReachesOf(Player* bot, Unit* focus)
{
    CouncilView const& view = ViewOf(bot);
    std::vector<ReachOf> reaches;
    if (!view.heal && focus && !(view.tendrils && focus == view.members.brundir))
        reaches.push_back(
            {focus, sPlayerbotAIConfig.SpellDistance + focus->GetCombatReach() + bot->GetCombatReach()});

    if (view.heal)
        for (Unit* member : view.members.All())
            if (Player* tank = member ? HeldBy(member) : nullptr; tank && PlayerbotAI::IsTank(tank))
                reaches.push_back(
                    {tank, ULDUAR_IRON_ASSEMBLY_HEALER_REACH + tank->GetCombatReach() + bot->GetCombatReach()});

    return reaches;
}
}

bool OpensOnStack(Player* bot, Position const& stack)
{
    IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot);
    uint32& openedForMs = MemoryOf(bot).openedForMs;
    if (ViewOf(bot).members.AliveCount() < 3 || !state || !state->engagedAtMs || openedForMs == state->engagedAtMs ||
        GetMSTimeDiffToNow(state->engagedAtMs) >= ULDUAR_IRON_ASSEMBLY_OPENING_MS)
        return false;

    if (bot->GetExactDist2d(stack) > ULDUAR_IRON_ASSEMBLY_SLOT_TOLERANCE)
        return true;

    openedForMs = state->engagedAtMs;
    return false;
}

IronAssemblyStand const& SettleCaster(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    Unit* focus = FocusOf(bot);
    Unit* brundir = view.members.brundir;
    float const storm = view.tendrils   ? ULDUAR_IRON_ASSEMBLY_TENDRILS_CLEARANCE
                        : view.overload ? ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE
                                        : 0.0f;
    std::vector<ReachOf> const reaches = ReachesOf(bot, focus);

    auto const fits = [&](Position const& place, StandFit fit)
    {
        bool const best = fit == StandFit::Best;
        float const fromBrundir = best ? std::max(storm, ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE) : storm;
        return ClearOf(place, RunesOfDeath(bot), RuneOfDeathGap(fit)) &&
               std::ranges::all_of(reaches, [&](ReachOf const& reach)
                                   { return reach.unit->GetExactDist2d(place) <= reach.yards - StandSlack(fit); }) &&
               (!brundir || brundir->GetExactDist2d(place) >= fromBrundir) &&
               (!best || !focus ||
                focus->GetExactDist2d(place) >= focus->GetCombatReach() + ULDUAR_IRON_ASSEMBLY_STAND_BOSS_GAP) &&
               std::ranges::all_of(reaches, [&](ReachOf const& reach) { return SeenFrom(bot, reach.unit, place); });
    };

    return Settle(bot, MemoryOf(bot).casterStand, focus ? focus->GetPosition() : ULDUAR_IRON_ASSEMBLY_ANCHOR, fits);
}

IronAssemblyStand const& SettleMolgeimTank(Player* bot, Unit* molgeim)
{
    IronAssemblyTargets const& members = ViewOf(bot).members;
    std::optional<Position> const casters = MiddleOf(bot, false);
    float const trail = molgeim->GetCombatReach() + DEFAULT_COMBAT_REACH + CONTACT_DISTANCE;

    auto const fits = [&](Position const& place, StandFit fit)
    {
        Position const boss =
            place.GetExactDist2d(*molgeim) > trail ? Toward(place, *molgeim, trail) : molgeim->GetPosition();
        std::vector<Position> const& runes = RunesOfDeath(bot);
        float const powerGap = ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_BOSS_OFFSET + StandSlack(fit);
        float const casterReach = Picking(fit) ? ULDUAR_IRON_ASSEMBLY_MOLGEIM_CASTER_PICK
                                               : ULDUAR_IRON_ASSEMBLY_MOLGEIM_CASTER_REACH;
        auto const farFrom = [&](Unit* member, float yards)
        { return !member || member->GetExactDist2d(boss) >= yards; };

        return ClearOf(place, runes, RuneOfDeathGap(fit)) &&
               ClearOf(boss, runes, std::max(RuneOfDeathGap(fit), ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS)) &&
               std::ranges::none_of(RunesOfPower(bot), [&](PowerRune const& power)
                                    { return power.centre.GetExactDist2d(boss) < powerGap; }) &&
               (!casters || casters->GetExactDist2d(boss) <= casterReach) &&
               (fit != StandFit::Best ||
                (farFrom(members.steelbreaker, ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_OWNER_RADIUS) &&
                 farFrom(members.brundir, ULDUAR_IRON_ASSEMBLY_OVERLOAD_CLEARANCE)));
    };

    return Settle(bot, MemoryOf(bot).tankStand, casters.value_or(molgeim->GetPosition()), fits);
}
}
