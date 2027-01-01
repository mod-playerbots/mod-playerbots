/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BossAuraActions.h"
#include "BossAuraTriggers.h"
#include "RazorscaleHarpoons.h"
#include "RazorscaleHazards.h"
#include "RazorscalePositions.h"
#include "RazorscaleState.h"
#include "RazorscaleTanks.h"
#include "RazorscaleTargets.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"

using namespace UldRazorscale;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr float ULDUAR_RAZORSCALE_NEAR_RADIUS = 117.0f;

bool NearRazorscale(Player* bot)
{
    return bot->GetExactDist(RAZORSCALE_ARENA_CENTER.x, RAZORSCALE_ARENA_CENTER.y, RAZORSCALE_LANDING_Z) <=
           ULDUAR_RAZORSCALE_NEAR_RADIUS;
}

void DefineRazorscale(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("razorscale avoid devouring flames", When(&FlameToLeave), "razorscale avoid devouring flames",
              Move(&LeaveFlame), ACTION_RAID + 4);
    rows.Node("razorscale pet control trigger", When(&HasPetToSend), "razorscale pet control action", Do(&SendPet),
              ACTION_RAID + 5);
    rows.Node("razorscale avoid sentinel", When(&SentinelTooClose), "razorscale avoid sentinel",
              Move(&LeaveSentinels), ACTION_RAID + 2);
    rows.Node("razorscale flying alone", When(&ArenaHoldDue), "razorscale ignore flying alone", Hold(&HoldArena),
              ACTION_MOVE + 5, EncounterRow::Mover);
    rows.Node("razorscale avoid whirlwind", When(&WhirlwindToLeave), "razorscale avoid whirlwind",
              Move(&LeaveWhirlwind), ACTION_RAID + 3);
    rows.Node("razorscale grounded", When(&GroundedMoveDue), "razorscale grounded", Hold(&TakeGround), ACTION_RAID,
              EncounterRow::Mover);
    rows.Node("razorscale harpoon trigger", When(&HarpoonToFire), "razorscale harpoon action", Move(&FireHarpoon),
              ACTION_MOVE);
    rows.Node("razorscale fuse armor trigger", When(&FuseArmorSwapDue), "razorscale fuse armor action",
              Do(&SwapMainTank), ACTION_RAID + 2);
    rows.Node("razorscale kill target trigger", WhenOffPick(&TargetToKill), "razorscale kill target action",
              AttackPick(&TargetToKill), ACTION_RAID);
    rows.Node("razorscale flames on the way", When(&RoundFlamesDue), "razorscale go round flames",
              Move(&GoRoundFlames), ACTION_MOVE - 1);
    rows.Node("razorscale flame breath trigger", When(&InFlameBreath), "razorscale flame breath action",
              Move(&LeaveFlameBreath), ACTION_RAID + 1);

    e.BetweenPulls(Rule<&NearRazorscale>,
                   [](EncounterBuilder& s)
                   {
                       s.Node(
                           "razorscale fire resistance trigger",
                           [](PlayerbotAI* botAI) -> Trigger*
                           { return new BossFireResistanceTrigger(botAI, "razorscale"); },
                           "razorscale fire resistance action",
                           [](PlayerbotAI* botAI) -> Action*
                           { return new BossFireResistanceAction(botAI, "razorscale"); },
                           ACTION_RAID);
                   });

    e.OwnTargeting("razorscale targeting", Role::Any, Rule<&HasTargetToKill>);
    e.Block("razorscale", Role::Any, Rule<&FlameNearby>,
            Family::CombatFormationMove | Family::TankFace | Family::Follow | Family::AvoidAoe);
    e.Block("razorscale", Role::Any, Rule<&FlameBeforeTarget>,
            Family::Reach | Family::Charge | Family::SetBehind | Family::RearFlank);
    e.Block("razorscale", Role::Any, Rule<&FlameBeforePatient>, Family::ReachHeal);
    e.Block("razorscale melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});
    rows.KeepStandingWalk("razorscale standing walk");

    e.Tick(&TickRazorscale);
}
}

EncounterDefinition const& UldRazorscaleDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_RAZORSCALE, BossStateGate, &DefineRazorscale);
    return definition;
}
