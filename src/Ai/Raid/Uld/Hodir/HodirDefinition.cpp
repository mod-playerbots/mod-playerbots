/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirBuffs.h"
#include "HodirIcicles.h"
#include "HodirShed.h"
#include "HodirStands.h"
#include "HodirStorm.h"
#include "HodirTanks.h"
#include "HodirTargets.h"
#include "HodirThreat.h"
#include "RaidTankDefensive.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"

using namespace UldHodir;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool DodgesIcicles(Player* bot) { return ViewOf(bot).engaged && !ViewOf(bot).tank; }
bool FreezeRun(Player* bot) { return ViewOf(bot).engaged && ViewOf(bot).freezing; }
bool FreezeRunInShelter(Player* bot) { return FreezeRun(bot) && InLandedShelter(bot); }
bool FreezeRunOutsideShelter(Player* bot) { return FreezeRun(bot) && !InLandedShelter(bot); }
bool Anchored(Player* bot)
{
    return ViewOf(bot).engaged && (ViewOf(bot).ranged || TankSeatOf(bot) != TankSeat::None);
}

void DefineHodir(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("hodir near snowpacked icicle", When(&ShelterWalkDue), "hodir move snowpacked icicle",
              Walk(&RunToShelter), ACTION_RAID + 6, EncounterRow::Mover);
    rows.Node("hodir icicle dodge", When(&IcicleDodgeDue), "hodir icicle dodge action", Walk(&DodgeIcicle),
              ACTION_RAID + 5, EncounterRow::Mover);
    rows.Node("hodir frozen blows swap", When(&FrozenBlowsSwapDue), "hodir frozen blows swap action",
              Tank(&TauntOffPartner), ACTION_RAID + 4);
    rows.Node("hodir tank defensive", When(&TankDefensive), "hodir tank defensive action", Do(&PressTankDefensive),
              ACTION_RAID + 4);
    rows.Node("hodir redirect threat", When(&RedirectDue), "hodir redirect threat action",
              Redirect(&RedirectTank, &RedirectDump), ACTION_RAID + 4);
    rows.Node("hodir threat step out", When(&ThreatStepOutDue), "hodir threat step out", Walk(&StepOutOfThreat),
              ACTION_RAID + 4, EncounterRow::Mover);
    rows.Node("hodir set dps priority", When(&PicksTargets), "hodir set dps priority action",
              Tank(&AttackFightTarget), ACTION_RAID + 3);
    rows.Node("hodir spread storm cloud", When(&StormCloudSpreadDue), "hodir spread storm cloud",
              Walk(&CarryStormCloud), ACTION_RAID + 2, EncounterRow::Mover);
    rows.Node("hodir collect storm power", When(&StormGatherDue), "hodir collect storm power",
              Walk(&WalkToStormGather), ACTION_RAID + 2, EncounterRow::Mover);
    rows.Node("hodir biting cold", When(&BitingColdUp), "hodir biting cold shed", Walk(&ShedBitingCold),
              ACTION_RAID + 1, EncounterRow::Mover);
    rows.Node("hodir frost resistance trigger", When(&FrostResistanceDue), "hodir frost resistance action",
              Do(&RaiseFrostResistance), ACTION_RAID);
    rows.Node("hodir raid position", When(&StandWalkDue), "hodir raid position action", Walk(&WalkToStand),
              ACTION_RAID, EncounterRow::Mover);

    e.Block("hodir guard multiplier", Role::Any, Rule<&TauntWouldBeSuicide>, Family::Taunt);
    e.Block("hodir tank defensive hold", Role::Tank, Rule<&TankDefensiveHeld>, 0, HeldTankDefensiveNames());
    e.OwnTargeting("hodir guard multiplier", Role::Any, Rule<&PicksTargets>,
                   Family::DpsAssist | Family::TankAssist | Family::DebuffOnAttacker);
    e.Multiplier<RaidVeto>(Family::Spell, "hodir breaker aoe hold multiplier", &VetoAoeOnIce);
    e.Multiplier<RaidVeto>(Family::Spell, "hodir storm gather cast hold", &VetoCastPastGather);
    e.Block("hodir storm gather hold", Role::Any, Rule<&StormGatherHeld>, Family::Reach | Family::SetBehind);
    e.Block("hodir storm carrier hold", Role::Any, Rule<&StormCloudSpreadDue>, Family::Reach | Family::SetBehind);
    e.Block("hodir guard multiplier", Role::Any, Rule<&FreezeRun>,
            Family::Charge | Family::Blink | Family::Disengage);
    e.OwnMovement("hodir guard multiplier", Role::Any, Rule<&FreezeRunOutsideShelter>, Family::Attack,
                  {"hodir move snowpacked icicle", "hodir icicle dodge action"});
    e.OwnMovement("hodir guard multiplier", Role::Any, Rule<&FreezeRunInShelter>, Family::Attack,
                  {"hodir move snowpacked icicle", "hodir icicle dodge action", "hodir biting cold shed"});
    e.Block("hodir icicle hold", Role::Any, Rule<&DodgesIcicles>, Family::AvoidAoe);
    e.Block("hodir guard multiplier", Role::Any, Rule<&TargetBehindIcicle>,
            Family::Reach | Family::ReachHeal | Family::SetBehind);
    e.Block("hodir icicle hold", Role::Any, Rule<&BehindIsInIcicle>, Family::SetBehind);
    e.Block("hodir tank spot hold", Role::Tank, Rule<&KeepsTankSpot>, Family::Reach);
    e.OwnMovement("hodir guard multiplier", Role::Any, Rule<&Anchored>,
                  Family::Attack | Family::Reach | Family::ReachHeal);
    e.Block("hodir paladin aura multiplier", Role::Any, Rule<&HoldsFrostResistance>, 0,
            {"devotion aura", "retribution aura", "concentration aura", "crusader aura", "sanctity aura",
             "shadow resistance aura", "fire resistance aura"});
    e.Block("hodir lust hold", Role::Any, Rule<&LustHeld>, 0, {"heroism", "bloodlust"});
    rows.KeepStandingWalk("hodir standing walk");

    e.Tick(&TickHodirEncounter);
    e.OnFightEnd(&ResetHodirEncounter);
}
}

EncounterDefinition const& UldHodirDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_HODIR, BossStateGate, &DefineHodir);
    return definition;
}
