/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanTargets.h"
#include "UldScripts.h"
#include <algorithm>
#include <cmath>

namespace UldFlameLeviathan
{
namespace
{
template <class Keep>
Unit* NearestOf(Player* bot, Unit* from, GuidVector const& guids, Keep const& keep)
{
    std::vector<Unit*> units;
    for (ObjectGuid const& guid : guids)
        units.push_back(AiOf(bot)->GetUnit(guid));

    return Lowest(
        units,
        [&](Unit* unit)
        {
            return unit && unit->GetEntry() != NPC_FLAME_LEVIATHAN && unit->GetEntry() != NPC_FL_TURRET &&
                   unit->GetEntry() != NPC_FL_DEFENSE_TURRET && keep(unit);
        },
        [from](Unit* unit) { return from->GetExactDist(unit); });
}

// speed and elevation must match PlayerbotAI::CastVehicleSpell
float VehicleShotSeconds(Unit* from, Position const& at)
{
    float const dist = from->GetExactDist(&at);
    float const elevation = dist >= 110.0f ? 1.0f : std::pow((dist + 10.0f) / 120.0f, 2.0f);
    return from->GetExactDist2d(&at) / (30.0f * std::cos(elevation));
}

FlameLeviathanLiftShot LeadLift(Unit* from, Unit* lift)
{
    Position aim = lift->GetPosition();
    float seconds = VehicleShotSeconds(from, aim);
    for (uint8 pass = 0; lift->isMoving() && pass < 2; ++pass)
    {
        aim = SpotAt(*lift, lift->GetOrientation(), lift->GetSpeed(MOVE_RUN) * seconds);
        aim.SetOrientation(lift->GetOrientation());
        seconds = VehicleShotSeconds(from, aim);
    }

    return {lift, aim, static_cast<uint32>(seconds * IN_MILLISECONDS)};
}

bool HeldByAnotherPost(Unit* add, Unit* from)
{
    Unit* victim = add->GetVictim();
    if (!victim || victim->GetEntry() != NPC_SALVAGED_SIEGE_ENGINE || from == victim ||
        from->GetVehicleBase() == victim)
        return false;

    bool posted = false;
    for (uint8 corner = 0; corner < ULDUAR_FL_ARENA_CORNERS.size(); ++corner)
        posted |= victim->GetExactDist2d(CornerPostPoint(corner)) <= ULDUAR_FL_CORNER_HOLD_RADIUS;

    return posted && (add->GetExactDist2d(victim) >= ULDUAR_FL_FIRE_CANNON_MIN_RANGE ||
                      InCone(victim, add, ULDUAR_FL_RAM_CONE_HALF_ANGLE, ULDUAR_FL_RAM_CONE_RADIUS));
}

std::vector<Unit*> Untaken(Player* bot, std::vector<Unit*> crates)
{
    FlameLeviathanState const* state = StateOf(bot);
    std::erase_if(crates, [state](Unit* crate)
                  { return crate->GetVehicle() || (state && state->cratesTaken.count(crate->GetGUID())); });
    return crates;
}
}

Unit* WeaponTarget(Player* bot)
{
    Unit* boss = Boss(bot);
    if (boss && boss->IsInCombat())
        return boss;

    Unit* attacker = NearestOf(bot, bot, GuidsFrom(bot, "attackers"), [](Unit*) { return true; });
    return attacker ? attacker
                    : NearestOf(bot, bot->GetVehicleBase(), PossibleTargets(bot),
                                [](Unit* unit) { return unit->IsAlive() && unit->IsInCombat(); });
}

Unit* FrozenVehicle(Player* bot, float minRange, float maxRange)
{
    Unit* from = bot->GetVehicleBase();
    Unit* best = nullptr;
    for (Player* member : Raiders(bot))
    {
        Unit* hull = member->IsAlive() ? HullOf(member) : nullptr;
        if (!hull || hull == from || !hull->HasAura(SPELL_FL_HODIRS_FURY_STUN))
            continue;

        float const dist = from->GetExactDist2d(hull);
        if (dist >= minRange && dist <= maxRange)
        {
            best = hull;
            maxRange = dist;
        }
    }

    return best;
}

Unit* BestAdd(Player* bot, float minRange, float maxRange, float splash, std::optional<Position> const& post)
{
    Unit* from = bot->GetVehicleBase();
    std::vector<Unit*> adds = Listed(bot, AddsInSight(bot), {NPC_FL_WRITHING_LASHER, NPC_FL_WARD_OF_LIFE});
    std::erase_if(adds, [](Unit* add) { return !add->IsAlive(); });

    return Lowest(
        adds,
        [&](Unit* add)
        {
            float const dist = from->GetExactDist2d(add);
            return dist >= minRange && dist <= maxRange &&
                   (!post || add->GetExactDist2d(*post) <= ULDUAR_FL_CORNER_HOLD_RADIUS) &&
                   !HeldByAnotherPost(add, from);
        },
        [&](Unit* add)
        {
            int32 const cluster =
                splash > 0.0f
                    ? std::ranges::count_if(adds, [&](Unit* other) { return add->GetExactDist2d(other) <= splash; })
                    : 0;
            return std::pair(-cluster, from->GetExactDist2d(add));
        });
}

Unit* AddInCone(Player* bot, float radius) { return BestAdd(bot, 0.0f, radius, 0.0f); }

std::vector<Unit*> FreeCrates(Player* bot)
{
    auto const inReach = [bot](Creature* crate) { return crate->GetDistance(bot) < ULDUAR_FL_CRATE_GRAB_RANGE; };
    if (SeesOnlyArena(bot) && std::ranges::none_of(InSightRange(bot, {NPC_FL_PYRITE_CONTAINER}), inReach))
        return {};

    return Untaken(bot, Listed(bot, NearestNpcs(bot), {NPC_FL_PYRITE_CONTAINER}));
}

std::vector<Unit*> ArenaCrates(Player* bot)
{
    std::vector<Creature*> const spotted = ArenaCreatures(bot, {NPC_FL_PYRITE_CONTAINER});
    return Untaken(bot, {spotted.begin(), spotted.end()});
}

std::optional<FlameLeviathanLiftShot> Mechanolift(Player* bot)
{
    auto& rockets = Mine(bot).rockets;
    std::erase_if(rockets, [](auto const& rocket) { return !rocket.second.Flying(); });

    Position const centre = ArenaCentre();
    auto const shotAt = [&](Unit* lift) -> std::optional<FlameLeviathanLiftShot>
    {
        if (rockets.contains(lift->GetGUID()) || !lift->IsAlive())
            return std::nullopt;

        FlameLeviathanLiftShot const shot = LeadLift(bot->GetVehicleBase(), lift);
        bool const drops = InArena(shot.aim) && (shot.aim.GetExactDist2d(centre) <= ULDUAR_FL_LIFT_DROP_RADIUS ||
                                                 !shot.aim.HasInArc(float(M_PI), &centre));
        return drops ? std::optional(shot) : std::nullopt;
    };
    if (SeesOnlyArena(bot) && std::ranges::none_of(InSightRange(bot, {NPC_FL_MECHANOLIFT}),
                                                   [&](Creature* lift) { return shotAt(lift).has_value(); }))
        return std::nullopt;

    for (Unit* lift : Listed(bot, PossibleTargets(bot), {NPC_FL_MECHANOLIFT}))
        if (std::optional<FlameLeviathanLiftShot> const shot = shotAt(lift))
            return shot;

    return std::nullopt;
}
}
