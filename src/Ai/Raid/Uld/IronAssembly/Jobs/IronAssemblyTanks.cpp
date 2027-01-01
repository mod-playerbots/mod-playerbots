/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyTanks.h"
#include "EncounterHelpers.h"
#include "IronAssemblyFocus.h"
#include "IronAssemblyLastRune.h"
#include "IronAssemblyMeltdown.h"
#include "IronAssemblySettle.h"
#include "IronAssemblyStands.h"
#include "LastMovementValue.h"
#include "Playerbots.h"
#include "ThreatManager.h"
#include <algorithm>
#include <limits>

namespace UldIronAssembly
{
namespace
{
Unit* DutyOf(Player* bot, Player* tank)
{
    CouncilView const& view = ViewOf(bot);
    std::vector<Player*> const& tanks = TanksOf(bot);
    std::size_t const rank = std::ranges::find(tanks, tank) - tanks.begin();
    if (rank == tanks.size())
        return nullptr;

    IronAssemblyTargets const& members = view.members;
    if (view.empowered)
        return rank < 2 ? members.steelbreaker : nullptr;

    std::vector<Unit*> bosses = {members.brundir, members.steelbreaker, members.molgeim};
    std::erase(bosses, nullptr);
    if (tanks.size() == 2 && bosses.size() == 3 && rank == 1)
        if (Unit* focus = FocusOf(bot); focus && focus != members.brundir)
            return focus;

    return rank < bosses.size() ? bosses[rank] : nullptr;
}

Player* TankOf(Player* bot, Unit* boss)
{
    for (Player* tank : TanksOf(bot))
        if (DutyOf(bot, tank) == boss)
            return tank;

    return nullptr;
}

float TankReach(Unit* boss) { return boss->GetCombatReach() + DEFAULT_COMBAT_REACH + CONTACT_DISTANCE; }

bool IsFocusedMolgeim(Player* bot, Unit* boss)
{
    return boss && boss->GetEntry() == NPC_MOLGEIM && FocusOf(bot) == boss;
}

std::optional<Position> RaidRune(Player* bot, Unit* boss)
{
    if (!IsFocusedMolgeim(bot, boss) || SoakRuneOf(bot).refused)
        return std::nullopt;

    SoakRune const& soak = SoakRuneOf(bot);
    float const gap = boss->GetExactDist2d(soak.centre);
    if (gap > ULDUAR_IRON_ASSEMBLY_RUNE_PULL_START && !RuneRepaysWalk(boss, soak, gap))
        return std::nullopt;

    return soak.centre;
}

Position RuneTankSpot(Player* bot, Unit* boss, Position const& rune)
{
    float const nearStop = ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_BOSS_OFFSET;
    float const farStop = nearStop + ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_BOSS_OVERSHOOT;
    float const reach = nearStop + TankReach(boss);
    float const minStack = boss->GetEntry() == NPC_BRUNDIR ? ULDUAR_IRON_ASSEMBLY_RUNE_SHIFT_BRUNDIR_MIN_STACK
                                                           : ULDUAR_IRON_ASSEMBLY_RUNE_SHIFT_MELEE_MIN_STACK;
    Position const stack = StackPoint(bot);
    bool const raidRune = IsFocusedMolgeim(bot, boss);
    std::vector<float> const stops = raidRune ? std::vector{nearStop, farStop, reach} : std::vector{nearStop, farStop};

    auto const miss = [&](float heading)
    {
        float yards = 0.0f;
        for (float off : stops)
        {
            Position const stop = Ahead(rune, heading, off);
            if (raidRune)
                for (Position const& death : RunesOfDeath(bot))
                    yards +=
                        std::max(ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS - death.GetExactDist2d(stop), 0.0f);
            else
                yards += std::max(minStack - stack.GetExactDist2d(stop), 0.0f) +
                         std::max(stack.GetExactDist2d(stop) - ULDUAR_IRON_ASSEMBLY_RUNE_SHIFT_MAX_STACK, 0.0f);
        }

        return yards;
    };

    Position const designed = DesignedSpot(boss);
    float const away = BearingOr(DesignOf(boss)->bearing, rune, designed);
    float heading = away;
    float best = std::numeric_limits<float>::max();
    for (int turn : {0, 1, -1, 2, -2, 3, -3, 4})
    {
        float const candidate = away + RAID_PI / 4.0f * static_cast<float>(turn);
        float const yards = miss(candidate);
        if (yards < best)
        {
            heading = candidate;
            best = yards;
        }

        if (best <= 0.0f)
            break;
    }

    Position spot = Ahead(rune, heading, reach);
    spot.m_positionZ = designed.GetPositionZ();
    return spot;
}

std::optional<Position> PullStop(Player* bot, Unit* boss, Position const& rune)
{
    Position const stop = Toward(rune, *boss, -TankReach(boss));
    for (Position const& spot : {stop, RuneTankSpot(bot, boss, rune)})
        if (!ClearOf(spot, RunesOfDeath(bot), ULDUAR_IRON_ASSEMBLY_RUNE_OF_DEATH_ROUTE_RADIUS) || !OnFloor(bot, spot))
            return std::nullopt;

    return stop;
}

std::optional<Position> RunePullSpot(Player* bot, Unit* boss, bool& pulling)
{
    std::optional<Position> const rune = boss->GetVictim() == bot ? RaidRune(bot, boss) : std::nullopt;
    float const gap = rune ? boss->GetExactDist2d(*rune) : 0.0f;
    if (gap > ULDUAR_IRON_ASSEMBLY_RUNE_PULL_START)
        pulling = true;
    else if (gap <= ULDUAR_IRON_ASSEMBLY_RUNE_PULL_DONE)
        pulling = false;

    return pulling ? PullStop(bot, boss, *rune) : std::nullopt;
}

std::optional<CouncilSpot> FindTankSpot(Player* bot)
{
    Unit* boss = AssignedBoss(bot);
    if (IsFocusedMolgeim(bot, boss) && boss->GetVictim() == bot && !RaidRune(bot, boss))
    {
        IronAssemblyStand const& stand = SettleMolgeimTank(bot, boss);
        if (stand.state == IronAssemblyStandState::Walk)
            return CouncilSpot{stand.goal, 0.0f};

        if (stand.state == IronAssemblyStandState::Hold)
            return CouncilSpot{bot->GetPosition(), ULDUAR_IRON_ASSEMBLY_TANK_SPOT_TOLERANCE};
    }

    std::optional<Position> const spot = BossTankSpot(bot, boss);
    return spot ? std::optional(CouncilSpot{*spot, ULDUAR_IRON_ASSEMBLY_TANK_SPOT_TOLERANCE}) : std::nullopt;
}
}

bool IronAssemblyTankAction::Execute(Event /*event*/)
{
    Unit* boss = AssignedBoss(bot);
    if (!boss)
    {
        _spotReached = false;
        return false;
    }

    if (CurrentTargetOf(bot) != boss)
        return Attack(boss);

    Unit* victim = boss->GetVictim();
    bool const shared = ViewOf(bot).empowered;
    bool const partnerHolds = shared && OtherTankOn(boss, bot);
    bool const swap = shared && MeltdownRoleOf(bot) == MeltdownRole::Taunt;
    if (victim != bot && (swap || !partnerHolds) && EncounterHelpers::CastClassTaunt(botAI, boss))
        return true;

    if (victim && !(shared ? victim == bot || partnerHolds : TankHolds(boss, bot)))
    {
        _spotReached = false;
        return false;
    }

    if (std::optional<HeldTankSpot> const held = HeldTankSpotOf(bot, boss))
        return WalkTo(held->at, held->tolerance, held->backpedal);

    if (std::optional<Position> const pull = RunePullSpot(bot, boss, _pullingToRune))
    {
        _spotReached = false;
        return bot->GetExactDist2d(*pull) > ULDUAR_IRON_ASSEMBLY_RUNE_PULL_TOLERANCE && Step(*pull);
    }

    std::optional<CouncilSpot> const& spot = TankSpotOf(bot);
    return spot && WalkTo(spot->at, spot->tolerance);
}

bool IronAssemblyTankAction::WalkTo(Position const& spot, float tolerance, bool backwards)
{
    _spotReached = bot->GetExactDist2d(spot) <= (_spotReached ? tolerance * 2.0f : tolerance);
    if (!_spotReached)
        return Step(spot, backwards);

    _stallSeen = false;
    return false;
}

bool IronAssemblyTankAction::Step(Position const& spot, bool backwards)
{
    std::optional<Position> const step = RouteStep(bot, spot);
    if (!step)
        return false;

    auto const walk = [&]()
    {
        MoveOutcome outcome = MoveOutcome::NotAllowed;
        _standing.Give(bot,
                       [&]
                       {
                           outcome = TryMoveTo(bot->GetMapId(), step->GetPositionX(), step->GetPositionY(),
                                               step->GetPositionZ(), false, false, false, true,
                                               MovementPriority::MOVEMENT_COMBAT, true, backwards);
                           return outcome == MoveOutcome::Issued;
                       });
        return outcome;
    };

    MoveOutcome const outcome = walk();
    bool const stalled =
        outcome == MoveOutcome::Duplicate && !bot->isMoving() && !bot->HasUnitState(UNIT_STATE_CASTING);
    bool const again = stalled && _stallSeen;
    _stallSeen = stalled && !again;
    if (!again)
        return outcome == MoveOutcome::Issued;

    AI_VALUE(LastMovement&, "last movement").clear();
    return walk() == MoveOutcome::Issued;
}

Player* OtherTankOn(Unit* boss, Player* member)
{
    Player* holder = boss ? HeldBy(boss) : nullptr;
    return holder && holder != member && holder->GetGroup() == member->GetGroup() && PlayerbotAI::IsTank(holder)
               ? holder
               : nullptr;
}

bool SwappedOut(Player* member, Unit* steelbreaker) { return PowerLeftMs(member) && OtherTankOn(steelbreaker, member); }

bool TankHolds(Unit* boss, Player* tank)
{
    if (boss->GetVictim() != tank)
        return false;

    float own = 0.0f;
    float others = 0.0f;
    bool taunting = false;
    for (ThreatReference const* ref : boss->GetThreatMgr().GetUnsortedThreatList())
    {
        if (ref->GetVictim() == tank)
        {
            own = ref->GetThreat();
            taunting = ref->IsTaunting();
        }
        else if (ref->IsAvailable())
            others = std::max(others, ref->GetThreat());
    }

    return !taunting || own >= others * ULDUAR_IRON_ASSEMBLY_HOLD_THREAT_LEAD;
}

std::vector<Player*> const& TanksOf(Player* bot)
{
    CouncilView& view = ViewOf(bot);
    return Once(view.tanks,
                [&]
                {
                    std::vector<Player*> tanks = Raid(bot);
                    std::erase_if(tanks,
                                  [&](Player* member)
                                  {
                                      return !AiOf(member) || !PlayerbotAI::IsTank(member) ||
                                             SwappedOut(member, view.members.steelbreaker);
                                  });
                    std::ranges::sort(tanks, {}, [](Player* tank) { return tank->GetGUID().GetRawValue(); });
                    return tanks;
                });
}

Unit* AssignedBoss(Player* bot)
{
    CouncilView& view = ViewOf(bot);
    if (!view.tank)
        return nullptr;

    return Once(view.assignedBoss, [bot] { return DutyOf(bot, bot); });
}

std::vector<Position> BrundirStops()
{
    constexpr uint8 STOPS = 6;
    constexpr float STOP_RADIUS = 10.0f;
    std::vector<Position> stops;
    for (uint8 i = 0; i < STOPS; ++i)
    {
        float const bearing = static_cast<float>(i) * 2.0f * static_cast<float>(M_PI) / STOPS;
        stops.emplace_back(ULDUAR_IRON_ASSEMBLY_ANCHOR.GetPositionX() + STOP_RADIUS * std::cos(bearing),
                           ULDUAR_IRON_ASSEMBLY_ANCHOR.GetPositionY() + STOP_RADIUS * std::sin(bearing),
                           ULDUAR_IRON_ASSEMBLY_ANCHOR.GetPositionZ());
    }

    return stops;
}

Player* SteelbreakerTank(Player* bot)
{
    Unit* steelbreaker = ViewOf(bot).members.steelbreaker;
    return steelbreaker ? TankOf(bot, steelbreaker) : nullptr;
}

Position DesignedSpot(Unit* boss)
{
    MemberDesign const* design = DesignOf(boss);
    return HallSpot(design->bearing, design->radius);
}

std::optional<Position> BossRuneOfPower(Player* bot, Unit* boss)
{
    if (IronAssemblyLastRune const* held = boss->GetEntry() == NPC_STEELBREAKER ? HeldRune(bot) : nullptr)
        return RuneLeftS(held->laidAt) > 0.0f ? std::optional(held->rune) : std::nullopt;

    if (std::optional<Position> const rune = RaidRune(bot, boss))
        return rune;

    Position const designed = DesignedSpot(boss);
    std::optional<Position> own;
    float nearest = ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_OWNER_RADIUS;
    for (PowerRune const& rune : RunesOfPower(bot))
    {
        float const off = rune.centre.GetExactDist2d(designed);
        if (off < nearest)
        {
            nearest = off;
            own = rune.centre;
        }
    }

    return own;
}

std::optional<Position> BossTankSpot(Player* bot, Unit* boss)
{
    if (!boss)
        return std::nullopt;

    if (IronAssemblyLastRune const* held = boss->GetEntry() == NPC_STEELBREAKER ? HeldRune(bot) : nullptr)
        return held->tank;

    if (std::optional<Position> const rune = BossRuneOfPower(bot, boss))
    {
        Position const shifted = RuneTankSpot(bot, boss, *rune);
        if (boss->GetEntry() != NPC_MOLGEIM || OnFloor(bot, shifted))
            return shifted;
    }

    return DesignedSpot(boss);
}

std::optional<CouncilSpot> const& TankSpotOf(Player* bot)
{
    return Once(ViewOf(bot).tankSpot, [bot] { return FindTankSpot(bot); });
}

bool RuneRepaysWalk(Unit* walker, SoakRune const& soak, float distance)
{
    return soak.leftS * walker->GetSpeed(MOVE_RUN) >= distance * ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_WALK_PAYBACK;
}

bool RuneReachesFocus(Player* bot, SoakRune const& soak)
{
    Unit* focus = FocusOf(bot);
    if (!focus || focus->GetEntry() == NPC_BRUNDIR ||
        focus->GetExactDist2d(soak.stand) <= ULDUAR_IRON_ASSEMBLY_RUNE_OF_POWER_CAST_REACH)
        return true;

    return focus->GetEntry() == NPC_MOLGEIM && RuneRepaysWalk(focus, soak, focus->GetExactDist2d(soak.centre)) &&
           PullStop(bot, focus, soak.centre) && TankOf(bot, focus);
}

bool TankDue(Player* bot)
{
    Unit* boss = ViewOf(bot).active ? AssignedBoss(bot) : nullptr;
    if (!boss || boss->GetVictim() != bot)
        return boss;

    if (std::optional<HeldTankSpot> const held = HeldTankSpotOf(bot, boss))
        return bot->GetExactDist2d(held->at) > held->tolerance;

    bool pulling = false;
    if (RunePullSpot(bot, boss, pulling))
        return true;

    std::optional<CouncilSpot> const& spot = TankSpotOf(bot);
    return spot && bot->GetExactDist2d(spot->at) > spot->tolerance;
}

bool TankWalking(Player* bot)
{
    Unit* boss = ViewOf(bot).active ? AssignedBoss(bot) : nullptr;
    return boss && !boss->HasUnitState(UNIT_STATE_CASTING) && TankHolds(boss, bot) && TankDue(bot);
}

bool AreaThreatHeld(Player* bot)
{
    CouncilView& view = ViewOf(bot);
    if (!view.tank || !view.active || view.members.AliveCount() < 2)
        return false;

    return Once(view.areaThreatHeld,
                [&]
                {
                    Unit* own = AssignedBoss(bot);
                    auto const inReach = [&](Unit* member)
                    {
                        return bot->GetExactDist2d(member) <= ULDUAR_IRON_ASSEMBLY_AREA_THREAT_REACH ||
                               (own && own->GetExactDist2d(member) <= ULDUAR_IRON_ASSEMBLY_AREA_THREAT_REACH);
                    };
                    auto const walking = [&](Player* tank, Unit* member)
                    {
                        return view.members.AliveCount() == 3 && tank->GetExactDist2d(*BossTankSpot(bot, member)) >
                                                                     ULDUAR_IRON_ASSEMBLY_TANK_SPOT_TOLERANCE * 2.0f;
                    };
                    return std::ranges::any_of(view.members.All(),
                                               [&](Unit* member)
                                               {
                                                   if (!member || member == own || !member->GetVictim() ||
                                                       !inReach(member))
                                                       return false;

                                                   Player* tank = TankOf(bot, member);
                                                   return tank && (walking(tank, member) || !TankHolds(member, tank));
                                               });
                });
}

Unit* UnheldMember(Player* bot)
{
    CouncilView const& view = ViewOf(bot);
    if (!view.tank || !view.active || view.members.AliveCount() != 3)
        return nullptr;

    std::vector<Player*> const& tanks = TanksOf(bot);
    if (tanks.size() != 2 || tanks.front() != bot)
        return nullptr;

    Unit* own = DutyOf(bot, tanks[0]);
    Unit* partner = DutyOf(bot, tanks[1]);
    for (Unit* member : view.members.All())
    {
        if (member == own || member == partner)
            continue;

        Unit* victim = member->GetVictim();
        Player* holder = victim ? victim->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
        if (!holder || holder == bot || holder->GetGroup() != bot->GetGroup())
            return nullptr;

        return victim == holder && PlayerbotAI::IsTank(holder) ? nullptr : member;
    }

    return nullptr;
}

bool TauntUnheld(Player* bot)
{
    Unit* member = UnheldMember(bot);
    return member && EncounterHelpers::CastClassTaunt(AiOf(bot), member);
}
}
