/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "YoggSaronSara.h"
#include "ObjectAccessor.h"
#include "Playerbots.h"
#include "UldEncounterGate.h"
#include "YoggSaronNova.h"
#include "YoggSaronState.h"
#include <algorithm>
#include <cmath>

namespace UldYoggSaron
{
namespace
{
bool HoldsAGuardian(Unit* attacker, Player* bot)
{
    return attacker->GetEntry() == NPC_GUARDIAN_OF_YS && attacker->IsAlive() && attacker->GetVictim() == bot;
}

std::optional<Position> TankPullSpot(Player* bot)
{
    if (!PlayerbotAI::IsTank(bot) || !YoggSaronInPhase1(bot) || !YoggSaronInPhase1Room(bot))
        return std::nullopt;

    Unit* pulled = Lowest(bot->getAttackers(),
                          [bot](Unit* attacker)
                          { return HoldsAGuardian(attacker, bot) && !YoggSaronGuardianOnTheStack(attacker); },
                          [](Unit* attacker) { return attacker->GetHealth(); });
    if (!pulled || YoggSaronHandoverState(bot).active)
        return std::nullopt;

    Position const& middle = ULDUAR_YOGG_SARON_MIDDLE;
    float const across = pulled->GetAngle(middle.GetPositionX(), middle.GetPositionY());
    return Position(middle.GetPositionX() + ULDUAR_YOGG_SARON_P1_TANK_PULL_OFFSET * std::cos(across),
                    middle.GetPositionY() + ULDUAR_YOGG_SARON_P1_TANK_PULL_OFFSET * std::sin(across),
                    middle.GetPositionZ());
}

bool WaitsOutNovaGap(Player* bot, Unit* guardian)
{
    return guardian->GetHealthPct() < ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT &&
           YoggSaronGuardianDiedWithin(bot, ULDUAR_YOGG_SARON_P1_NOVA_GAP_MS);
}

bool WaitsOnLowerNeighbour(Player* bot, Unit* guardian)
{
    constexpr float radius = ULDUAR_YOGG_SARON_P1_NOVA_CHAIN_RADIUS;
    return guardian->GetHealthPct() < ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT &&
           std::ranges::any_of(LivingAround(bot, guardian, {NPC_GUARDIAN_OF_YS}, radius),
                               [guardian](Creature* other)
                               {
                                   return other != guardian && other->GetHealth() < guardian->GetHealth() &&
                                          other->GetExactDist2d(guardian) <= radius;
                               });
}

bool Waits(Player* bot, Unit* guardian)
{
    return WaitsOutNovaGap(bot, guardian) || WaitsOnLowerNeighbour(bot, guardian);
}

Creature* HeldFocus(YoggSaronEncounterState const* state, Player* bot)
{
    return state && state->phase1Focus ? ObjectAccessor::GetCreature(*bot, state->phase1Focus) : nullptr;
}

template <class Close>
bool LowGuardianNear(Player* bot, Unit* focus, Close const& close)
{
    if (focus && !focus->IsAlive())
        focus = nullptr;

    return std::ranges::any_of(
        GuardiansAround(bot, sPlayerbotAIConfig.SightDistance),
        [&](Creature* guardian)
        {
            return guardian != focus && guardian->GetHealthPct() < ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT &&
                   (close(guardian) ||
                    (focus && guardian->GetExactDist2d(focus) <= ULDUAR_YOGG_SARON_P1_AOE_HOLD_RADIUS));
        });
}
}

std::vector<Creature*> GuardiansAround(Player* bot, float radius)
{
    return LivingAround(bot, {NPC_GUARDIAN_OF_YS}, radius);
}

void YoggSaronTickHandover(YoggSaronEncounterState& state, Player* bot)
{
    Creature* yogg = LivingYogg(bot);
    if (!yogg)
        return;

    uint32 const now = getMSTime();
    if (!yogg->HasAura(SPELL_SHADOW_BARRIER) && !YoggSaronNearestCreature(bot, NPC_BRAIN))
    {
        state.handoverRingMs = 0;
        if (!state.handoverStartMs)
            state.handoverStartMs = now;

        return;
    }

    if (state.handoverStartMs)
    {
        state.handoverRingMs = now;
        state.handoverStartMs = 0;
    }

    if (state.handoverRingMs && getMSTimeDiff(state.handoverRingMs, now) >= ULDUAR_YOGG_SARON_HANDOVER_HOLD_MS)
        state.handoverRingMs = 0;
}

YoggSaronHandover YoggSaronHandoverState(Player* bot)
{
    YoggSaronEncounterState const* state = YoggSaronStateOf(bot);
    if (!state)
        return {};

    bool const active = state->handoverStartMs != 0;
    bool const holding = !active && state->handoverRingMs &&
                         getMSTimeDiff(state->handoverRingMs, getMSTime()) < ULDUAR_YOGG_SARON_HANDOVER_HOLD_MS;
    return {active, (active || holding) && (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsMelee(bot))};
}

bool YoggSaronHandoverChased(Player* bot)
{
    return std::ranges::any_of(bot->getAttackers(),
                               [bot](Unit* attacker)
                               {
                                   return HoldsAGuardian(attacker, bot) &&
                                          bot->GetExactDist2d(attacker) <= ULDUAR_YOGG_SARON_SHADOW_NOVA_CLEAR_RADIUS;
                               });
}

bool YoggSaronHandoverBackLine(Player* bot)
{
    YoggSaronHandover const handover = YoggSaronHandoverState(bot);
    return handover.active && handover.clearing && !PlayerbotAI::IsTank(bot) && !YoggSaronHandoverChased(bot) &&
           FromMiddle(bot) >= ULDUAR_YOGG_SARON_P1_BACK_LINE_INNER_EDGE;
}

bool YoggSaronCloudsCanWake(Player* bot) { return !YoggSaronHandoverState(bot).active; }

bool YoggSaronBotTankAlive(Player* bot)
{
    if (!bot->GetGroup())
        return PlayerbotAI::IsTank(bot);

    return std::ranges::any_of(Raiders(bot),
                               [](Player* member)
                               { return member->IsAlive() && PlayerbotAI::IsTank(member) && IsYoggSaronBot(member); });
}

bool YoggSaronLeftoverGuardianKillable(Player* bot, Unit* guardian)
{
    return guardian && guardian->IsAlive() && !Waits(bot, guardian);
}

bool YoggSaronPhase1GuardianKillable(Player* bot, Unit* guardian)
{
    return YoggSaronLeftoverGuardianKillable(bot, guardian) &&
           (YoggSaronGuardianOnTheStack(guardian) ||
            guardian->GetHealthPct() > ULDUAR_YOGG_SARON_P1_PARK_HEALTH_PCT || YoggSaronHandoverState(bot).active ||
            !YoggSaronBotTankAlive(bot));
}

bool YoggSaronLowGuardianTakesOver(Unit* candidate, Unit* current)
{
    return candidate->GetHealthPct() < ULDUAR_YOGG_SARON_P1_NOVA_GAP_HEALTH_PCT &&
           candidate->GetHealth() < current->GetHealth();
}

Unit* YoggSaronPhase1TauntTarget(Player* bot)
{
    return Lowest(
        GuardiansAround(bot, sPlayerbotAIConfig.SightDistance),
        [bot](Creature* guardian)
        {
            Player* victim = AiOf(bot)->GetPlayer(guardian->GetTarget());
            return !(victim && PlayerbotAI::IsTank(victim)) && !YoggSaronGuardianOnTheStack(guardian) &&
                   bot->GetDistance(guardian) <= ULDUAR_YOGG_SARON_P1_TAUNT_RANGE;
        },
        [](Creature* guardian) { return guardian->GetHealth(); });
}

Unit* YoggSaronPhase1StackTarget(Player* bot)
{
    std::vector<Creature*> const guardians = GuardiansAround(bot, ULDUAR_YOGG_SARON_P1_TAUNT_RANGE);
    auto const inReach = [bot](Creature* guardian) { return bot->IsWithinMeleeRange(guardian); };

    Creature* const killable = Lowest(
        guardians, [&](Creature* guardian)
        { return inReach(guardian) && YoggSaronPhase1GuardianKillable(bot, guardian); },
        [](Creature* guardian) { return guardian->GetHealth(); });
    if (killable)
        return killable;

    return Lowest(guardians, inReach, [](Creature* guardian) { return -static_cast<int64>(guardian->GetHealth()); });
}

Unit* YoggSaronPhase1TankHeldTarget(Player* bot)
{
    if (!YoggSaronHandoverState(bot).clearing && EdgeFromMiddle(bot) > ULDUAR_YOGG_SARON_P1_CLOUD_FREE_RADIUS)
        return nullptr;

    Unit* current = CurrentTargetOf(bot);
    if (!current || !current->IsAlive() || current->GetEntry() != NPC_GUARDIAN_OF_YS || !Waits(bot, current))
        return nullptr;

    Unit* hold = YoggSaronPhase1StackTarget(bot);
    bool const better = hold && hold != current &&
                        (YoggSaronPhase1GuardianKillable(bot, hold) || hold->GetHealth() > current->GetHealth());
    return better ? current : nullptr;
}

Unit* YoggSaronPhase1Focus(Player* bot)
{
    Creature* held = HeldFocus(YoggSaronStateOf(bot), bot);
    return YoggSaronInPhase1Room(bot) || YoggSaronPhase1GuardianKillable(bot, held) ? held : nullptr;
}

void ElectYoggSaronPhase1Focus(YoggSaronEncounterState& state, Player* bot)
{
    if (!YoggSaronInPhase1Room(bot))
        return;

    Creature* const held = HeldFocus(&state, bot);
    std::vector<Creature*> killable = GuardiansAround(bot, sPlayerbotAIConfig.SightDistance);
    std::erase_if(killable, [bot](Creature* guardian) { return !YoggSaronPhase1GuardianKillable(bot, guardian); });

    bool const handover = YoggSaronHandoverState(bot).active;
    bool const onStack = std::ranges::any_of(killable, YoggSaronGuardianOnTheStack);
    Creature* const best = Lowest(
        killable,
        [&](Creature* guardian) { return handover || !onStack || YoggSaronGuardianOnTheStack(guardian); },
        [](Creature* guardian) { return guardian->GetHealth(); });

    if (YoggSaronPhase1GuardianKillable(bot, held) &&
        !(best && best != held && YoggSaronLowGuardianTakesOver(best, held)) &&
        (handover || YoggSaronGuardianCountsForSara(held) || !onStack))
        return;

    state.phase1Focus = best ? best->GetGUID() : ObjectGuid::Empty;
}

bool YoggSaronPhase1AoeHold(Player* bot)
{
    return LowGuardianNear(bot, HeldFocus(YoggSaronStateOf(bot), bot), [](Creature* guardian)
                           { return EdgeFromMiddle(guardian) <= ULDUAR_YOGG_SARON_P1_AOE_HOLD_RADIUS; });
}

bool YoggSaronLeftoverAoeHold(Player* bot)
{
    return LowGuardianNear(bot, CurrentTargetOf(bot), [bot](Creature* guardian)
                           { return guardian->GetExactDist2d(bot) <= ULDUAR_YOGG_SARON_P1_AOE_HOLD_RADIUS; });
}

Position YoggSaronCloudLead(Creature* cloud, uint32 leadMs)
{
    float const travel = cloud->GetSpeed(MOVE_RUN) * leadMs / IN_MILLISECONDS;
    float const heading = cloud->GetOrientation();
    return Position(cloud->GetPositionX() + std::cos(heading) * travel,
                    cloud->GetPositionY() + std::sin(heading) * travel, cloud->GetPositionZ());
}

bool YoggSaronRouteClearOfClouds(Player* bot, std::vector<Position> const& clouds, float x, float y, bool mayLeaveOne)
{
    constexpr float avoid = ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS;
    constexpr float slack = 0.1f;
    YoggSaronRayLeg::Leg const walk{bot->GetPositionX(), bot->GetPositionY(), x, y};
    return std::ranges::none_of(
        clouds,
        [&](Position const& cloud)
        {
            float const nearest = mayLeaveOne ? std::min(avoid, bot->GetExactDist2d(cloud) - slack) : avoid;
            return YoggSaronRayLeg::Gap(walk, cloud.GetPositionX(), cloud.GetPositionY()) < nearest;
        });
}

bool YoggSaronWalkCrossesCloud(Player* bot, Position const& to, Position const* exempt, float exemptRadius)
{
    constexpr float avoid = ULDUAR_YOGG_SARON_CLOUD_AVOID_RADIUS;
    float const leg = bot->GetExactDist2d(to.GetPositionX(), to.GetPositionY());
    float const speed = bot->GetSpeed(MOVE_RUN);
    uint32 const arrivalMs = speed > 0.0f ? static_cast<uint32>(leg / speed * IN_MILLISECONDS) : 0;
    float const legX = to.GetPositionX() - bot->GetPositionX();
    float const legY = to.GetPositionY() - bot->GetPositionY();

    std::vector<Creature*> const clouds = LivingAround(bot, {NPC_OMINOUS_CLOUD}, leg + avoid);
    if (std::ranges::any_of(clouds, [bot](Creature* cloud) { return bot->GetExactDist2d(cloud) < avoid; }))
        return false;

    for (Creature* cloud : clouds)
    {
        if (exempt && cloud->GetExactDist2d(exempt) <= exemptRadius)
            continue;

        for (uint32 step = 0; step <= ULDUAR_YOGG_SARON_WALK_CLOUD_STEPS; ++step)
        {
            float const share = static_cast<float>(step) / ULDUAR_YOGG_SARON_WALK_CLOUD_STEPS;
            Position const at = YoggSaronCloudLead(cloud, static_cast<uint32>(arrivalMs * share));
            if (at.GetExactDist2d(bot->GetPositionX() + legX * share, bot->GetPositionY() + legY * share) < avoid)
                return true;
        }
    }

    return false;
}

bool YoggSaronTankHoldsSpot(Player* bot) { return YoggSaronHandoverState(bot).clearing || TankPullSpot(bot); }

bool OffTheStack(Player* bot)
{
    if ((!PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsMelee(bot)) || YoggSaronNovaFrail(bot))
        return false;

    YoggSaronMine& mine = Mine(bot);
    float const fromSara = EdgeFromMiddle(bot);
    bool const pile = !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot);
    float const leash = pile ? ULDUAR_YOGG_SARON_P1_PILE_LEASH : ULDUAR_YOGG_SARON_P1_LEASH;
    float const release = pile ? ULDUAR_YOGG_SARON_P1_PILE_RELEASE : ULDUAR_YOGG_SARON_P1_LEASH_RELEASE;
    bool const beyond = fromSara > (mine.returning ? release : leash);
    bool const clearing = YoggSaronHandoverState(bot).clearing;

    if (clearing || (!beyond && fromSara >= ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS))
    {
        mine.returning = false;
        return clearing;
    }

    bool const returning = beyond && YoggSaronInPhase1Approach(bot) && YoggSaronInPhase1(bot);
    mine.returning = returning;

    std::optional<Position> const spot = returning ? std::nullopt : TankPullSpot(bot);
    return returning || (spot && bot->GetExactDist2d(*spot) > ULDUAR_YOGG_SARON_P1_TANK_PULL_ARRIVED);
}

bool WalkToTheStack(YoggSaronWalker& legs, Player* bot)
{
    if (!YoggSaronHandoverState(bot).clearing)
        return legs.GoTo(TankPullSpot(bot).value_or(ULDUAR_YOGG_SARON_MIDDLE));

    if (PlayerbotAI::IsTank(bot))
        return legs.GoTo(ULDUAR_YOGG_SARON_HANDOVER_TANK_SPOT);

    Position const& spot =
        YoggSaronHandoverChased(bot) ? ULDUAR_YOGG_SARON_HANDOVER_TANK_SPOT : ULDUAR_YOGG_SARON_P1_RANGED_SPOT;
    TakeOverWalk(bot, spot);
    return legs.GoTo(spot);
}

bool OffPhase1Station(Player* bot)
{
    if (!AiOf(bot)->CanMove() ||
        (!PlayerbotAI::IsRanged(bot) && !PlayerbotAI::IsHeal(bot) && !YoggSaronNovaFrail(bot)) ||
        !YoggSaronInPhase1Approach(bot))
        return false;

    Position const& spot = ULDUAR_YOGG_SARON_P1_RANGED_SPOT;
    bool& parked = Mine(bot).parked;
    float const fromSara = EdgeFromMiddle(bot);
    float const fromSpot = bot->GetDistance2d(spot.GetPositionX(), spot.GetPositionY());
    float const stack =
        ULDUAR_YOGG_SARON_P1_RANGED_STACK_RADIUS * (parked ? ULDUAR_YOGG_SARON_P1_PARKED_STACK_SCALE : 1.0f);
    bool const offBand = std::abs(fromSara - ULDUAR_YOGG_SARON_P1_RANGED_STATION_RADIUS) >
                         ULDUAR_YOGG_SARON_P1_RANGED_BAND_TOLERANCE;

    parked = fromSara <= ULDUAR_YOGG_SARON_P1_ROOM_RADIUS && !offBand && fromSpot <= stack;
    return !parked && YoggSaronInPhase1(bot);
}

bool WalkToPhase1Station(YoggSaronWalker& legs, Player* bot)
{
    return YoggSaronWalkMakingProgress(bot, "p1station", ULDUAR_YOGG_SARON_P1_RANGED_SPOT) &&
           legs.GoTo(ULDUAR_YOGG_SARON_P1_RANGED_SPOT);
}
}
