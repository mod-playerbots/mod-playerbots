/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FlameLeviathanDrive.h"
#include "FlameLeviathanCatapult.h"
#include "FlameLeviathanCrew.h"
#include "FlameLeviathanFuel.h"
#include "FlameLeviathanHazards.h"
#include "FlameLeviathanKite.h"
#include "FlameLeviathanPosts.h"
#include "FlameLeviathanRam.h"
#include "FlameLeviathanStands.h"
#include "FlameLeviathanStations.h"
#include "FlameLeviathanTargets.h"
#include "FlameLeviathanVents.h"
#include "LastMovementValue.h"
#include "Playerbots.h"
#include "RaidDifficulty.h"
#include "SpellAuras.h"
#include "UldScripts.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace UldFlameLeviathan
{
namespace
{
constexpr float HAZARD_FAN_STEP = 0.6f;
constexpr std::array HAZARD_FAN = {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.8f, -1.8f, 2.4f, -2.4f, 3.0f};

uint32 StrictFire(Unit* hull) { return hull->GetEntry() == NPC_SALVAGED_DEMOLISHER ? FL_TOWER_FLAMES : 0; }

struct Driver
{
    RaidWalkAction& act;
    Player* bot;
    Unit* boss;
    Unit* hull;
    uint32 entry;
    FlameLeviathanMine& mine;

    float Facing(Unit* unit) const { return hull->GetAngle(unit); }

    bool DriveTo(Position const& goal, std::optional<float> facing,
                 MovementPriority priority = MovementPriority::MOVEMENT_COMBAT,
                 float arrive = ULDUAR_FL_ARRIVE_TOLERANCE)
    {
        if (hull->GetExactDist2d(goal) <= arrive)
        {
            if (!mine.parked)
                hull->StopMoving();

            mine.parked = true;
            if (facing && TurnBetween(*facing, hull->GetOrientation()) > ULDUAR_FL_FACING_TOLERANCE)
                hull->SetFacingTo(*facing);

            return false;
        }

        if (mine.issued && !mine.parked && hull->isMoving() &&
            mine.issued->GetExactDist2d(goal) < ULDUAR_FL_REPOSITION_EPSILON)
            return true;

        LastMovement& last = act.Booked();
        MovementPriority const held = last.priority;
        if (held == priority)
            last.priority = static_cast<MovementPriority>(static_cast<int>(priority) - 1);

        if (!act.WalkTo(goal, priority))
        {
            last.priority = held;
            return false;
        }

        mine.issued = goal;
        mine.parked = false;
        return true;
    }

    std::optional<Position> Detour(Position const& goal, bool mayClose, float margin = ULDUAR_FL_TOWER_HAZARD_MARGIN,
                                   float maxTurn = float(M_PI))
    {
        std::vector<Unit*> const fires = HazardsNear(bot, FL_TOWER_FLAMES);
        if (AheadClear(hull, goal, ULDUAR_FL_KITE_FIRE_LOOKAHEAD, fires, margin))
            return std::nullopt;

        uint32 const now = getMSTime();
        if (getMSTimeDiff(mine.detourSideMs, now) > ULDUAR_FL_DETOUR_SIDE_HOLD_MS ||
            mine.detourGoal.GetExactDist2d(goal) > ULDUAR_FL_DETOUR_GOAL_SHIFT)
            mine.detourSide = 0;

        std::array fan = HAZARD_FAN;
        std::ranges::stable_sort(
            fan, {},
            [this](float offset)
            {
                int32 const steps = static_cast<int32>(std::lround(std::fabs(offset) / HAZARD_FAN_STEP));
                return offset * mine.detourSide < 0.0f ? 2 * (steps + ULDUAR_FL_DETOUR_SIDE_STEPS) + 1 : 2 * steps;
            });

        float const bearing = hull->GetAngle(&goal);
        for (float const offset : fan)
        {
            Position const detour = SpotAt(*hull, bearing + offset, ULDUAR_FL_KITE_DETOUR_STEP);
            if (std::fabs(offset) > maxTurn || !InArena(detour) ||
                (!mayClose && boss->GetExactDist2d(detour) < boss->GetExactDist2d(hull)) ||
                !LegClear(hull, *hull, detour, fires, margin))
                continue;

            if (offset != 0.0f)
                mine.detourSide = offset > 0.0f ? 1 : -1;

            if (mine.detourSide)
            {
                mine.detourSideMs = now;
                mine.detourGoal = goal;
            }

            return detour;
        }

        return std::nullopt;
    }

    bool CanRefresh(Aura* own) const
    {
        return PyriteRunsOut(bot, own) && hull->GetPower(POWER_ENERGY) >= ULDUAR_FL_PYRITE_BARREL_COST &&
               IsBarrelReady(hull) && !BarrelCostsBoost(bot);
    }

    bool MayStartTurn(uint32 sinceMs)
    {
        if (entry != NPC_SALVAGED_DEMOLISHER || sinceMs < ULDUAR_FL_TURN_AGAIN_MS || !IsCrewUsable(bot) ||
            hull->HasAura(SPELL_FL_PASSENGER_LOADED))
            return false;

        Aura* own = TrackBarrels(bot, boss);
        if (!CanRefresh(own) || hull->HasInArc(CAST_ANGLE_IN_FRONT, boss) ||
            hull->GetExactDist2d(boss) > ULDUAR_FL_HURL_BOULDER_MAX_RANGE)
            return false;

        float const closing = boss->GetSpeed(MOVE_RUN) * ULDUAR_FL_TURN_MS / IN_MILLISECONDS;
        Aura* pursued = hull->GetAura(SPELL_FL_PURSUED);
        return !boss->IsWithinCombatRange(hull, ULDUAR_FL_BATTERING_RAM_CAST_RANGE + closing) &&
               (!pursued || pursued->GetDuration() + int32(mine.barrels.leadMs) >= own->GetDuration());
    }

    bool TurnsToThrow(bool clearLeg)
    {
        uint32 const now = getMSTime();
        uint32 const sinceMs = getMSTimeDiff(mine.turnMs, now);
        bool const turns = clearLeg && (mine.turning ? sinceMs < ULDUAR_FL_TURN_MS : MayStartTurn(sinceMs)) &&
                           IsClearToStand(bot);
        if (turns && !mine.turning)
        {
            mine.turnMs = now;
            act.Booked().clear();
        }

        mine.turning = turns;
        return turns;
    }

    void Kite()
    {
        mine.dodgeGoal.reset();
        AdvanceKite(mine, hull, boss);

        Position goal = KiteNode(mine.kiteNode);
        float const margin = boss->IsWithinCombatRange(hull, ULDUAR_FL_BATTERING_RAM_CAST_RANGE)
                                 ? 0.0f
                                 : ULDUAR_FL_TOWER_HAZARD_MARGIN;
        bool const clearLeg =
            AheadClear(hull, goal, ULDUAR_FL_KITE_FIRE_LOOKAHEAD, HazardsNear(bot, FL_TOWER_FLAMES), margin);
        if (TurnsToThrow(clearLeg))
        {
            DriveTo(hull->GetPosition(), Facing(boss));
            return;
        }

        if (!clearLeg)
        {
            std::optional<Position> detour = Detour(goal, false, margin, ULDUAR_FL_KITE_DETOUR_MAX_TURN);
            if (!detour)
            {
                std::vector<Unit*> const fires =
                    HazardsNear(bot, FL_TOWER_FLAMES,
                                ULDUAR_FL_KITE_REROUTE_LOOKAHEAD + ULDUAR_FL_INFERNO_RADIUS +
                                    DEFAULT_WORLD_OBJECT_SIZE + hull->GetObjectSize() + margin);
                int32 const reroute = KiteAwayNode(hull, boss, &fires, margin);
                if (reroute >= 0 && reroute != mine.kiteNode)
                {
                    TakeKiteNode(mine, boss, reroute);
                    goal = KiteNode(reroute);
                }
                else
                    detour = Detour(goal, false, margin);
            }

            goal = detour.value_or(goal);
        }

        DriveTo(goal, std::nullopt, MovementPriority::MOVEMENT_FORCED);
        if (hull->HasInArc(float(M_PI) / 2.0f, boss))
            return;

        if (entry == NPC_SALVAGED_SIEGE_ENGINE)
            CastOnSelf(bot, SPELL_FL_STEAM_RUSH, ULDUAR_FL_STEAM_RUSH_COST, ULDUAR_FL_STEAM_RUSH_COOLDOWN_MS);
        else if (entry == NPC_VEHICLE_CHOPPER && !hull->HasAura(SPELL_FL_SPEED_BOOST))
            CastOnSelf(bot, SPELL_FL_SPEED_BOOST, ULDUAR_FL_SPEED_BOOST_COST, ULDUAR_FL_SPEED_RECAST_MS);
    }

    void EndKite()
    {
        if (mine.kiteNode < 0)
            return;

        mine.kiteNode = -1;
        mine.turning = false;
        act.Booked().priority = MovementPriority::MOVEMENT_NORMAL;
    }

    std::optional<Position> DodgeGoal(float away, float step, float reach, bool keepsShockRange)
    {
        std::vector<Unit*> const hazards = HazardsNear(bot, FL_TOWER_ALL);
        auto const usable = [&](Position const& goal)
        {
            return InArena(goal) && SpotClear(hull, goal, hazards, ULDUAR_FL_ARRIVE_TOLERANCE) &&
                   LegClear(hull, *hull, goal, hazards, 0.0f);
        };
        if (mine.dodgeGoal && usable(*mine.dodgeGoal))
            return mine.dodgeGoal;

        std::optional<Position> compromise;
        for (float const travel : {step, step + reach, step + 2.0f * reach})
            for (float const offset : HAZARD_FAN)
            {
                Position const goal = SpotAt(*hull, away + offset, travel);
                if (!usable(goal))
                    continue;

                if (!keepsShockRange ||
                    boss->GetExactDist2d(goal) - boss->GetObjectSize() <= ULDUAR_FL_ELECTROSHOCK_CONE_RADIUS)
                    return goal;

                if (!compromise)
                    compromise = goal;
            }

        return compromise;
    }

    bool Dodge()
    {
        bool const ventDuty = !IsShutdown(boss) && IsVentReserve(bot) &&
                              MsToNextVent(bot, boss) <= ULDUAR_FL_VENT_RUSH_LEAD_MS;
        Unit* hazard = HazardAtHull(bot, ventDuty ? uint32(FL_TOWER_STORM) : StrictFire(hull));
        float const reach = hazard ? HazardReach(hazard, hull) : 0.0f;
        float const step =
            hazard ? reach + 2.0f * ULDUAR_FL_ARRIVE_TOLERANCE - hull->GetExactDist2d(hazard) : 0.0f;
        if (step <= 0.0f)
        {
            mine.dodgeGoal.reset();
            return false;
        }

        float const away = hazard->GetAngle(hull);
        mine.dodgeGoal = DodgeGoal(away, step, reach, ventDuty);
        if (!DriveTo(mine.dodgeGoal.value_or(SpotAt(*hull, away, step)),
                     ventDuty ? std::optional(Facing(boss)) : std::nullopt, MovementPriority::MOVEMENT_FORCED))
            mine.dodgeGoal.reset();

        return true;
    }

    bool ClearRam()
    {
        if (!MustClearRam(bot))
            return false;

        Unit* centre = RamCentre(bot);
        float const step = ULDUAR_FL_BATTERING_RAM_RADIUS + hull->GetObjectSize() - hull->GetExactDist2d(centre) +
                           2.0f * ULDUAR_FL_ARRIVE_TOLERANCE;
        DriveTo(SpotAt(*hull, centre->GetAngle(hull), step), Facing(boss), MovementPriority::MOVEMENT_FORCED);
        return true;
    }

    bool Evade()
    {
        if (!IsShutdown(boss) && IsChased(bot))
        {
            Kite();
            return true;
        }

        EndKite();
        return Dodge() || ClearRam();
    }

    void ThrowInPassing()
    {
        if (entry != NPC_SALVAGED_DEMOLISHER)
            return;

        Aura* own = TrackBarrels(bot, boss);
        if (!CanRefresh(own) || !hull->HasInArc(CAST_ANGLE_IN_FRONT, boss) ||
            getMSTimeDiff(mine.turnMs, getMSTime()) < ULDUAR_FL_TURN_AIM_MS)
            return;

        if (Shoot(bot, SPELL_FL_HURL_PYRITE_BARREL, boss))
            mine.barrels.inFlight.push_back(getMSTime());
    }

    bool LineUpCatapult()
    {
        if (entry != NPC_SALVAGED_DEMOLISHER || !hull->HasAura(SPELL_FL_PASSENGER_LOADED))
            return false;

        Position const aim = ThrowAim(boss);
        if (hull->GetExactDist2d(aim) <= ULDUAR_FL_THROW_MAX_RANGE)
            DriveTo(hull->GetPosition(), hull->GetAngle(&aim));
        else
            DriveTo(Toward(aim, *hull, ULDUAR_FL_THROW_APPROACH), Facing(boss));

        return true;
    }

    bool Meet(Unit* other, float gap, float arrive)
    {
        Position goal = Toward(*other, *hull, gap);
        if (SpotClear(hull, goal, HazardsNear(bot, FL_TOWER_FLAMES), ULDUAR_FL_TOWER_HAZARD_MARGIN))
            goal = Detour(goal, true).value_or(goal);

        DriveTo(goal, Facing(other), MovementPriority::MOVEMENT_COMBAT, arrive);
        return true;
    }

    bool HoldCorner(uint8 corner)
    {
        Position const post = CornerPostPoint(corner);
        if (hull->GetExactDist2d(post) > ULDUAR_FL_STEAM_RUSH_DIST + ULDUAR_FL_ARRIVE_TOLERANCE &&
            hull->HasInArc(ULDUAR_FL_STEAM_RUSH_AIM_ARC, &post))
            CastOnSelf(bot, SPELL_FL_STEAM_RUSH, ULDUAR_FL_STEAM_RUSH_COST, ULDUAR_FL_STEAM_RUSH_COOLDOWN_MS);

        Unit* add = AddInCone(bot, ULDUAR_FL_RAM_CONE_RADIUS);
        return DriveTo(post, add ? Facing(add) : hull->GetAngle(&ULDUAR_FL_ARENA_CORNERS[corner]));
    }

    bool RushToVents()
    {
        uint32 const toVent = MsToNextVent(bot, boss);
        if ((toVent && toVent < ULDUAR_FL_STEAM_RUSH_GCD_MS) || toVent > ULDUAR_FL_VENT_RUSH_LEAD_MS ||
            hull->GetExactDist2d(boss) - boss->GetObjectSize() <= ULDUAR_FL_STEAM_RUSH_DIST ||
            hull->GetSpellHistory()->HasCooldown(SPELL_FL_STEAM_RUSH) ||
            hull->GetPower(POWER_ENERGY) < ULDUAR_FL_STEAM_RUSH_COST + ULDUAR_FL_ELECTROSHOCK_COST ||
            OnGlobalCooldown(hull, SPELL_FL_STEAM_RUSH) || MustClearRam(bot) || HazardAtHull(bot, FL_TOWER_STORM))
            return false;

        Position const landing = Toward(*hull, *boss, ULDUAR_FL_STEAM_RUSH_DIST);
        Unit* centre = RamCentre(bot);
        if ((centre &&
             centre->GetExactDist2d(landing) <= ULDUAR_FL_BATTERING_RAM_RADIUS + hull->GetObjectSize()) ||
            !LegClear(hull, *hull, landing, HazardsNear(bot, FL_TOWER_FLAMES), 0.0f))
            return false;

        if (!hull->HasInArc(ULDUAR_FL_STEAM_RUSH_AIM_ARC, boss))
        {
            hull->StopMoving();
            hull->SetFacingToObject(boss);
            return true;
        }

        return CastOnSelf(bot, SPELL_FL_STEAM_RUSH, ULDUAR_FL_STEAM_RUSH_COST, ULDUAR_FL_STEAM_RUSH_COOLDOWN_MS);
    }

    bool HoldStand()
    {
        FlameLeviathanStand const stand = StandOf(bot);
        Position goal = stand.goal;
        if (stand.driving)
            goal = Detour(goal, true, ULDUAR_FL_STAND_PATCH_MARGIN).value_or(goal);

        Unit* add = AddInCone(bot, ULDUAR_FL_RAM_CONE_RADIUS);
        return DriveTo(goal, Facing(add ? add : boss), MovementPriority::MOVEMENT_COMBAT, ULDUAR_FL_STAND_ARRIVE);
    }

    bool HoldStation()
    {
        if (entry == NPC_SALVAGED_DEMOLISHER)
            return HoldStand();

        bool const tarLead = entry == NPC_VEHICLE_CHOPPER && IsTarLead(bot);
        if (float const lead = tarLead ? TarLeadDistance(bot, boss) : 0.0f; lead > 0.0f)
            return DriveTo(AheadOf(boss, lead), boss->GetAngle(hull));

        bool const onVents = IsVentReserve(bot);
        float standDist = ULDUAR_FL_SIEGE_STAND_DIST;
        float coneRadius = onVents ? 0.0f : ULDUAR_FL_RAM_CONE_RADIUS;
        if (entry == NPC_VEHICLE_CHOPPER)
        {
            standDist = ULDUAR_FL_CHOPPER_STAND_DIST;
            coneRadius = tarLead ? 0.0f : ULDUAR_FL_SONIC_HORN_CONE_RADIUS;
        }
        else if (onVents && !IsShutdown(boss) && MsToNextVent(bot, boss) > ULDUAR_FL_VENT_APPROACH_LEAD_MS)
            standDist = ULDUAR_FL_BATTERING_RAM_CAST_RANGE + hull->GetCombatReach() + ULDUAR_FL_ARRIVE_TOLERANCE;

        if (onVents && !IsShutdown(boss) && RushToVents())
            return true;

        Position goal = StationPoint(bot, boss, standDist, onVents);
        goal = Detour(goal, true).value_or(goal);
        Unit* add = coneRadius > 0.0f ? AddInCone(bot, coneRadius) : nullptr;
        return DriveTo(goal, Facing(add ? add : boss));
    }

    bool Work()
    {
        if (hull->IsNonMeleeSpellCast(false, true, true) || LineUpCatapult())
            return true;

        float const gap = hull->GetObjectSize() + 1.0f;
        Player* passenger = ChopperPassenger(hull);
        if (Unit* demolisher = passenger ? FerryTarget(passenger) : nullptr)
            return Meet(demolisher, demolisher->GetObjectSize() + gap, ULDUAR_FL_FERRY_ARRIVE);

        if (Player* member = PickupFor(bot))
            return Meet(member, gap, ULDUAR_FL_PICKUP_ARRIVE);

        if (std::optional<uint8> const corner = CornerPost(bot))
            return HoldCorner(*corner);

        return HoldStation();
    }
};
}

bool DriveUrgent(Player* bot)
{
    return IsDriver(bot) && Engaged(bot) &&
           ((!IsShutdown(Boss(bot)) && IsChased(bot)) || MustClearRam(bot) ||
            HazardAtHull(bot, StrictFire(bot->GetVehicleBase())));
}

bool DriveVehicle(RaidWalkAction& act, Player* bot)
{
    if (!IsDriver(bot) || !Engaged(bot))
        return false;

    Unit* hull = bot->GetVehicleBase();
    Driver driver{act, bot, Boss(bot), hull, hull->GetEntry(), Mine(bot)};
    bool const evading = driver.Evade();
    bool const driving = evading || driver.Work();
    if (evading)
        driver.ThrowInPassing();

    return driving;
}
}
