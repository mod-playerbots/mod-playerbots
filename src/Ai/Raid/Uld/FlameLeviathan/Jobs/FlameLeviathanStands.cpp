/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanStands.h"
#include "Creature.h"
#include "FlameLeviathanFuel.h"
#include "FlameLeviathanHazards.h"
#include "FlameLeviathanRam.h"
#include "FlameLeviathanTargets.h"
#include "UldScripts.h"
#include <algorithm>
#include <iterator>

namespace UldFlameLeviathan
{
namespace
{
constexpr float GRID_LOW_X = 180.0f;
constexpr float GRID_HIGH_X = 370.0f;
constexpr float GRID_LOW_Y = -120.0f;
constexpr float GRID_HIGH_Y = 40.0f;
constexpr float GRID_STEP = 8.0f;

struct Rig
{
    Unit* hull;
    Player* driver;
    FlameLeviathanStand stand;
    bool free;
    bool chased;
};

struct Field
{
    Position him;
    std::vector<Unit*> hazards;
    std::vector<Unit*> fires;
    std::vector<Unit*> crates;
    std::vector<Rig> rigs;
};

std::vector<Position> const& Grid()
{
    static std::vector<Position> const grid = []
    {
        std::vector<Position> points;
        for (float x = GRID_LOW_X; x <= GRID_HIGH_X; x += GRID_STEP)
            for (float y = GRID_LOW_Y; y <= GRID_HIGH_Y; y += GRID_STEP)
                points.emplace_back(x, y, ArenaCentre().GetPositionZ());

        return points;
    }();

    return grid;
}

bool IsFire(Unit* hazard)
{
    return hazard->GetEntry() == NPC_FL_MIMIRONS_INFERNO || hazard->GetEntry() == NPC_FL_MIMIRONS_INFERNO_TARGET;
}

bool StandClear(Unit* hull, Position const& spot, std::vector<Unit*> const& hazards, float slack)
{
    return std::ranges::all_of(
        hazards,
        [&](Unit* hazard)
        {
            uint32 const entry = hazard->GetEntry();
            float const margin =
                entry == NPC_FL_MIMIRONS_INFERNO ? ULDUAR_FL_STAND_PATCH_MARGIN : ULDUAR_FL_TOWER_HAZARD_MARGIN;
            float const safe = HazardReach(hazard, hull) + margin + slack;
            if (hazard->GetExactDist2d(spot) < safe)
                return false;

            if (entry != NPC_FL_MIMIRONS_INFERNO_TARGET || !hazard->isMoving())
                return true;

            float const second = hazard->GetSpeed(MOVE_RUN);
            return SpotAt(*hazard, hazard->GetOrientation(), second).GetExactDist2d(spot) >= safe &&
                   SpotAt(*hazard, hazard->GetOrientation(), 2.0f * second).GetExactDist2d(spot) >= safe;
        });
}

bool CrateWithin(std::vector<Unit*> const& crates, Position const& spot, float yards)
{
    return std::ranges::any_of(crates, [&](Unit* crate) { return crate->GetExactDist2d(spot) <= yards; });
}

bool Crowded(Field const& field, Rig const& rig)
{
    return std::ranges::any_of(field.rigs,
                               [&](Rig const& other)
                               {
                                   return other.hull != rig.hull && !other.chased && !other.stand.driving &&
                                          (!other.free || other.hull->GetGUID() < rig.hull->GetGUID()) &&
                                          other.hull->GetExactDist2d(rig.hull) < ULDUAR_FL_STAND_CROWD;
                               });
}

bool MustLeave(Field const& field, Rig const& rig, bool wantsCrate)
{
    float const yards = rig.hull->GetExactDist2d(field.him);
    return yards > ULDUAR_FL_STAND_FAR || yards < ULDUAR_FL_STAND_NEAR ||
           !StandClear(rig.hull, rig.hull->GetPosition(), field.hazards, 0.0f) || Crowded(field, rig) ||
           (wantsCrate && !CrateWithin(field.crates, rig.hull->GetPosition(), ULDUAR_FL_CRATE_GRAB_RANGE));
}

std::optional<Position> PickStand(Field const& field, Rig const& rig, bool wantsCrate)
{
    std::vector<Position> spots;
    std::ranges::copy_if(
        Grid(), std::back_inserter(spots),
        [&](Position const& spot)
        {
            float const yards = field.him.GetExactDist2d(spot);
            return yards >= ULDUAR_FL_STAND_PICK_NEAR && yards <= ULDUAR_FL_STAND_PICK_FAR &&
                   std::ranges::none_of(field.rigs,
                                        [&](Rig const& other)
                                        {
                                            return other.hull != rig.hull && !other.chased &&
                                                   other.stand.goal.GetExactDist2d(spot) < ULDUAR_FL_STAND_SPACING;
                                        }) &&
                   StandClear(rig.hull, spot, field.hazards, ULDUAR_FL_STAND_PICK_SLACK);
        });

    auto const prefer = [&spots](auto const& fits)
    {
        if (std::ranges::any_of(spots, fits))
            std::erase_if(spots, [&](Position const& spot) { return !fits(spot); });
    };
    if (wantsCrate)
        prefer([&](Position const& spot) { return CrateWithin(field.crates, spot, ULDUAR_FL_STAND_CRATE_PICK); });

    prefer([&](Position const& spot)
           { return LegClear(rig.hull, *rig.hull, spot, field.fires, ULDUAR_FL_STAND_PATCH_MARGIN); });

    auto const nearest =
        std::ranges::min_element(spots, {}, [&](Position const& spot) { return rig.hull->GetExactDist2d(spot); });
    return nearest != spots.end() ? std::optional(*nearest) : std::nullopt;
}
}

void TickStands(FlameLeviathanState& state, Player* bot, Unit* boss)
{
    bool const walks = boss->isMoving() && !boss->HasUnitState(UNIT_STATE_STUNNED);
    float const lead =
        walks ? std::min(boss->GetSpeed(MOVE_RUN) * ULDUAR_FL_STAND_LEAD_S, ULDUAR_FL_STATION_LEAD_MAX) : 0.0f;
    Field field{SpotAt(*boss, boss->GetOrientation(), lead), ArenaHazards(bot), {}, ArenaCrates(bot), {}};
    std::ranges::copy_if(field.hazards, std::back_inserter(field.fires), IsFire);

    for (Player* member : Raiders(bot))
    {
        Unit* hull = DrivenHull(member, NPC_SALVAGED_DEMOLISHER);
        if (!hull || !hull->IsAlive())
            continue;

        bool const chased = !IsShutdown(boss) && IsChased(member);
        bool const free =
            AiOf(member) && !chased && IsCrewUsable(member) && !hull->HasAura(SPELL_FL_PASSENGER_LOADED);
        FlameLeviathanStand stand = state.pull.stands[hull->GetGUID()];
        if (!free || hull->GetExactDist2d(stand.goal) <= ULDUAR_FL_STAND_ARRIVE)
            stand.driving = false;
        if (!stand.driving)
            stand = {hull->GetPosition()};

        field.rigs.push_back({hull, member, stand, free, chased});
    }

    std::ranges::sort(field.rigs, {},
                      [](Rig const& rig) { return std::pair(rig.hull->GetPower(POWER_ENERGY), rig.hull->GetGUID()); });

    state.pull.stands.clear();
    for (Rig& rig : field.rigs)
    {
        FlameLeviathanStand& stand = rig.stand;
        if (rig.free)
        {
            bool const wantsCrate = !field.crates.empty() && WantsCrate(state, rig.driver);
            stand.driving = stand.driving || MustLeave(field, rig, wantsCrate);
            if (stand.driving)
            {
                if (std::optional<Position> const spot = PickStand(field, rig, wantsCrate))
                    stand.goal = *spot;
                else
                    stand = {rig.hull->GetPosition()};
            }
        }

        state.pull.stands[rig.hull->GetGUID()] = stand;
    }
}

FlameLeviathanStand StandOf(Player* driver)
{
    Unit* hull = driver->GetVehicleBase();
    FlameLeviathanStand stand;
    if (FlameLeviathanState const* state = StateOf(driver))
        if (auto const known = state->pull.stands.find(hull->GetGUID()); known != state->pull.stands.end())
            stand = known->second;

    if (!stand.driving)
        stand.goal = hull->GetPosition();

    return stand;
}

bool IsClearToStand(Player* driver)
{
    Unit* hull = driver->GetVehicleBase();
    return StandClear(hull, hull->GetPosition(), ArenaHazards(driver), 0.0f);
}
}
