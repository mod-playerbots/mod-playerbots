/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyLastRune.h"
#include "CellImpl.h"
#include "DynamicObject.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "IronAssemblyStands.h"
#include "IronAssemblyTanks.h"
#include "PlayerbotAI.h"
#include "Timer.h"
#include <algorithm>
#include <list>

namespace UldIronAssembly
{
namespace
{
constexpr uint32 LAST_RUNE_ELECT_MS = 250;

std::vector<Position> RunesOfDeathOutlasting(Player* bot, int32 waitMs)
{
    std::list<WorldObject*> found;
    Acore::AllWorldObjectsInRange check(bot, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SWEEP_RADIUS);
    Acore::WorldObjectListSearcher<Acore::AllWorldObjectsInRange> searcher(bot, found, check,
                                                                           GRID_MAP_TYPE_MASK_DYNAMICOBJECT);
    Cell::VisitObjects(bot, searcher, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_SWEEP_RADIUS);

    std::vector<Position> runes;
    for (WorldObject* object : found)
    {
        DynamicObject* rune = object->ToDynObject();
        uint32 const spellId = rune ? rune->GetSpellId() : 0;
        if ((spellId == SPELL_RUNE_OF_DEATH_10_MAN || spellId == SPELL_RUNE_OF_DEATH_25_MAN) &&
            rune->GetDuration() > waitMs)
            runes.push_back(rune->GetPosition());
    }

    return runes;
}

bool PickMeltdownPoint(Player* bot, Position const& tank, Position& point)
{
    float const across = BearingOr(ULDUAR_IRON_ASSEMBLY_MELTDOWN_POINT_BEARING, tank, ULDUAR_IRON_ASSEMBLY_ANCHOR);
    for (float radius : {30.0f, 34.0f, 38.0f, 42.0f})
        for (int turn : {0, 1, -1, 2, -2, 3, -3, 4, -4})
        {
            point = HallSpot(across + ULDUAR_IRON_ASSEMBLY_LAST_RUNE_HEADING_STEP * static_cast<float>(turn), radius);
            if (point.GetExactDist2d(tank) >=
                    ULDUAR_IRON_ASSEMBLY_EMPOWERED_SPREAD_RING_RADIUS + ULDUAR_IRON_ASSEMBLY_MELTDOWN_CLEARANCE &&
                OnFloor(bot, point))
                return true;
        }

    return false;
}

bool PlaceAlong(float heading, Player* bot, Unit* steelbreaker, std::vector<Position> const& runesOfDeath,
                IronAssemblyLastRune& place)
{
    float const offset = ULDUAR_IRON_ASSEMBLY_LAST_RUNE_BOSS_OFFSET;
    float const stop = steelbreaker->GetCombatReach() + DEFAULT_COMBAT_REACH + CONTACT_DISTANCE;
    place.heading = heading;
    place.pull = Ahead(place.rune, heading, offset - stop);
    place.tank = Ahead(place.rune, heading, offset + ULDUAR_IRON_ASSEMBLY_LAST_RUNE_TANK_GAP);

    Position const spots[] = {place.pull, Ahead(place.rune, heading, offset), place.tank};
    auto const clear = [&](Position const& spot)
    { return ClearOf(spot, runesOfDeath, ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS); };
    return ClearOf(place.rune, runesOfDeath, ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_MIN_FROM_DEATH) &&
           std::ranges::all_of(spots, clear) &&
           place.tank.GetExactDist2d(ULDUAR_IRON_ASSEMBLY_ANCHOR) <=
               ULDUAR_IRON_ASSEMBLY_LAST_RUNE_MAX_FROM_ANCHOR &&
           std::ranges::all_of(spots, [bot](Position const& spot) { return OnFloor(bot, spot); }) &&
           FillsRing(bot, place.tank) && PickMeltdownPoint(bot, place.tank, place.meltdown);
}

bool PlaceAround(Player* bot, Unit* steelbreaker, std::vector<Position> const& runesOfDeath,
                 IronAssemblyLastRune& place)
{
    if (RuneLeftS(place.laidAt) < ULDUAR_IRON_ASSEMBLY_LAST_RUNE_MIN_LEFT_S)
        return false;

    float const home = BearingOr(ULDUAR_IRON_ASSEMBLY_STEELBREAKER_BEARING, place.rune, *steelbreaker);
    for (int turn : {0, 1, -1, 2, -2, 3, -3, 4, -4, 5, -5, 6, -6, 7, -7, 8})
        if (PlaceAlong(home + ULDUAR_IRON_ASSEMBLY_LAST_RUNE_HEADING_STEP * static_cast<float>(turn), bot,
                       steelbreaker, runesOfDeath, place))
            return true;

    return false;
}

void ElectLastRune(IronAssemblyLastRune& place, Player* bot, IronAssemblyTargets const& members)
{
    std::vector<Position> const runesOfDeath = RunesOfDeathOutlasting(
        bot, static_cast<int32>(members.molgeim->GetHealthPct() * ULDUAR_IRON_ASSEMBLY_LAST_RUNE_MOLGEIM_PCT_MS));
    std::vector<PowerRune> runes = RunesOfPower(bot);
    std::ranges::sort(runes, std::ranges::greater(), &PowerRune::laidAt);

    IronAssemblyLastRune picked;
    for (PowerRune const& rune : runes)
    {
        bool const same =
            place.taken && place.laidAt == rune.laidAt && place.rune.GetExactDist2d(rune.centre) < 1.0f;
        IronAssemblyLastRune next = same ? place : IronAssemblyLastRune();
        next.rune = rune.centre;
        next.laidAt = rune.laidAt;

        bool const fits = same ? PlaceAlong(place.heading, bot, members.steelbreaker, runesOfDeath, next)
                               : PlaceAround(bot, members.steelbreaker, runesOfDeath, next);
        if (!fits)
            continue;

        picked = next;
        picked.taken = true;
        break;
    }

    picked.electedAtMs = place.electedAtMs;
    place = picked;
}

bool AtLastRune(IronAssemblyLastRune const& place, Unit* steelbreaker)
{
    if (steelbreaker->GetExactDist2d(place.rune) <= ULDUAR_IRON_ASSEMBLY_LAST_RUNE_ARRIVED)
        return true;

    Unit* victim = steelbreaker->GetVictim();
    return victim && !steelbreaker->isMoving() && steelbreaker->IsWithinMeleeRange(victim) &&
           victim->GetExactDist2d(place.pull) <= ULDUAR_IRON_ASSEMBLY_RUNE_PULL_TOLERANCE * 2.0f;
}
}

IronAssemblyLastRune const* HeldRune(Player const* bot)
{
    IronAssemblyEncounterState const* state = IronAssemblyStateOf(bot);
    return state && state->lastRune.taken ? &state->lastRune : nullptr;
}

std::optional<HeldTankSpot> HeldTankSpotOf(Player* bot, Unit* boss)
{
    IronAssemblyLastRune const* place = boss->GetEntry() == NPC_STEELBREAKER ? HeldRune(bot) : nullptr;
    if (!place)
        return std::nullopt;

    if (boss->GetVictim() == bot && !place->arrived && RuneLeftS(place->laidAt) > 0.0f)
        return HeldTankSpot{place->pull, ULDUAR_IRON_ASSEMBLY_RUNE_PULL_TOLERANCE, true};

    return HeldTankSpot{place->tank};
}

bool HealerWaits(Player* bot)
{
    IronAssemblyEncounterState const* state = ViewOf(bot).heal && HeldRune(bot) ? IronAssemblyStateOf(bot) : nullptr;
    if (!state || !state->steelbreakerAloneAtMs)
        return false;

    auto const ahead = std::ranges::count_if(
        Raid(bot), [bot](Player* member) { return PlayerbotAI::IsHeal(member) && member->GetGUID() < bot->GetGUID(); });
    return GetMSTimeDiffToNow(state->steelbreakerAloneAtMs) < ahead * ULDUAR_IRON_ASSEMBLY_LAST_RUNE_HEALER_STEP_MS;
}

void UpdateLastRune(IronAssemblyEncounterState& state, Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    IronAssemblyTargets const& members = view.members;
    IronAssemblyLastRune& place = state.lastRune;
    if (members.AliveCount() == 3)
    {
        place = IronAssemblyLastRune();
        state.steelbreakerAloneAtMs = 0;
        return;
    }

    Unit* steelbreaker = members.steelbreaker;
    if (!steelbreaker)
        return;

    place.arrived = place.arrived || (place.taken && AtLastRune(place, steelbreaker));
    uint32 const now = std::max<uint32>(getMSTime(), 1);
    if (view.empowered)
    {
        if (!state.steelbreakerAloneAtMs)
            state.steelbreakerAloneAtMs = now;

        return;
    }

    if (members.brundir || members.molgeim->GetHealthPct() > ULDUAR_IRON_ASSEMBLY_LAST_RUNE_MOLGEIM_PCT ||
        steelbreaker->GetVictim() != bot || AssignedBoss(bot) != steelbreaker ||
        (place.electedAtMs && getMSTimeDiff(place.electedAtMs, now) < LAST_RUNE_ELECT_MS))
        return;

    place.electedAtMs = now;
    ElectLastRune(place, bot, members);
}
}
