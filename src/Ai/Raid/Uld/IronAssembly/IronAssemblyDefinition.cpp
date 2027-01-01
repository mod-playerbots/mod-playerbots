/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IronAssemblyBattleRez.h"
#include "IronAssemblyCasts.h"
#include "IronAssemblyFocus.h"
#include "IronAssemblyGuards.h"
#include "IronAssemblyHazards.h"
#include "IronAssemblyMeltdown.h"
#include "IronAssemblyNature.h"
#include "IronAssemblyPunch.h"
#include "IronAssemblyRebuff.h"
#include "IronAssemblyStands.h"
#include "IronAssemblyState.h"
#include "IronAssemblyTanks.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"

using namespace UldIronAssembly;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
Trigger* NatureAspectTrigger(PlayerbotAI* botAI, std::string const& name)
{
    return new RaidResistAuraTrigger(botAI, name, ULD_IRON_ASSEMBLY_RESIST_AURA);
}

Action* NatureAspectAction(PlayerbotAI* botAI, std::string const& name)
{
    return new RaidRaiseResistAuraAction(botAI, name, ULD_IRON_ASSEMBLY_RESIST_AURA);
}

Action* HoldAssignedBoss(PlayerbotAI* botAI, std::string const& name)
{
    return new IronAssemblyTankAction(botAI, name);
}

void DefineIronAssembly(EncounterBuilder& e)
{
    e.BetweenPulls(Rule<&HoldsSpreadSlot>,
                   [](EncounterBuilder& s)
                   {
                       RaidRowBuilder between(s);
                       between.Node("iron assembly reset encounter state trigger", When(&SpreadSlotStale),
                                    "iron assembly reset encounter state action", Do(&DropSpreadSlot),
                                    ACTION_EMERGENCY + 10);
                   });

    RaidRowBuilder rows(e);
    rows.Node("iron assembly overload trigger", When(&InOverload), "iron assembly overload action",
              Walk(&EscapeOverload), ACTION_EMERGENCY + 6, EncounterRow::Mover);
    rows.Node("iron assembly lightning tendrils trigger", When(&InTendrils), "iron assembly lightning tendrils action",
              Walk(&EscapeTendrils), ACTION_EMERGENCY + 6, EncounterRow::Mover);
    rows.Node("iron assembly rune of death trigger", When(&NearRuneOfDeath, 200), "iron assembly rune of death action",
              Walk(&EscapeRunes), ACTION_EMERGENCY + 5, EncounterRow::Mover);
    rows.Node("iron assembly interrupt trigger", When(&InterruptDue), "iron assembly interrupt action",
              Do(&CastPick<&BrundirInterrupt>), ACTION_EMERGENCY + 4);
    rows.Node("iron assembly meltdown run out trigger", When(&RunsOut), "iron assembly meltdown run out action",
              Walk(&RunOut), ACTION_EMERGENCY + 3, EncounterRow::Mover);
    rows.Node("iron assembly meltdown step out trigger", When(&MeltdownStepOut),
              "iron assembly meltdown step out action", Walk(&StepOut), ACTION_EMERGENCY + 3, EncounterRow::Mover);
    rows.Node("iron assembly fusion punch defensive trigger", WhenReady(&PunchDefensive),
              "iron assembly fusion punch defensive action", Press(&PunchDefensive),
              ACTION_EMERGENCY + 2);
    rows.Node("iron assembly tank battle rez trigger", When(&RezDue), "iron assembly tank battle rez action",
              Walk(&RaiseTank), ACTION_RAID + 7, EncounterRow::Mover);
    rows.Node("iron assembly tank assignment trigger", When(&TankDue), "iron assembly tank assignment action",
              HoldAssignedBoss, ACTION_RAID + 6);
    rows.Node("iron assembly unheld taunt trigger", When(&UnheldMember), "iron assembly unheld taunt action",
              Do(&TauntUnheld), ACTION_RAID + 5);
    rows.Node("iron assembly shield of runes trigger", When(&ShieldDispel), "iron assembly shield of runes action",
              Do(&CastPick<&ShieldDispel>), ACTION_RAID + 4);
    rows.Node("iron assembly fusion punch dispel trigger", When(&PunchDispel),
              "iron assembly fusion punch dispel action", Do(&CastPick<&PunchDispel>), ACTION_RAID + 3);
    rows.Node("iron assembly nature aspect trigger", NatureAspectTrigger, "iron assembly nature aspect action",
              NatureAspectAction, ACTION_RAID + 2);
    rows.Node("iron assembly nature totem trigger", When(&NatureTotemDue), "iron assembly nature totem action",
              Do(&RaiseNatureTotem), ACTION_RAID + 2);
    rows.Node("iron assembly tank rebuff trigger", When(&RebuffDue), "iron assembly tank rebuff action",
              Do(&RebuffTank), ACTION_RAID + 2);
    rows.Node("iron assembly redirect threat trigger", When(&RedirectTank), "iron assembly redirect threat action",
              Do(&RedirectThreat), ACTION_RAID + 2);
    rows.Node("iron assembly spike heal trigger", When(&SpikeTank), "iron assembly spike heal action", Do(&HealSpike),
              ACTION_RAID + 1.5f);
    rows.Node("iron assembly rune of power melee trigger", When(&MeleeRuneSpot),
              "iron assembly rune of power melee action", Walk(&WalkToMeleeRune), ACTION_RAID + 1, EncounterRow::Mover);
    rows.Node("iron assembly set dps priority trigger", When(&AttacksFocus), "iron assembly set dps priority action",
              Tank(&AttackFocus), ACTION_RAID + 1);
    rows.Node("iron assembly raid position trigger", When(&RaidSpotDue), "iron assembly raid position action",
              Walk(&WalkToRaidSpot), ACTION_RAID, EncounterRow::Mover);

    e.OwnTargeting("iron assembly disable automatic targeting", Role::Any, Rule<&OwnsTargets>);
    e.OwnMovement("iron assembly movement guard", Role::Any, Rule<&HazardMove>,
                  Family::Attack | Family::Reach | Family::ReachHeal);
    e.Block("iron assembly charge guard", Role::Any, Rule<&BrundirHazard>, Family::Charge);
    e.Block("iron assembly overload stand", Role::NonTank, Rule<&InOverload>, Family::Reach | Family::ReachHeal);
    e.Block("iron assembly meltdown carrier hold", Role::Tank, Rule<&MeltdownCarrierAway>,
            Family::Reach | Family::ReachHeal | Family::Charge);
    e.OwnMovement("iron assembly meltdown melee guard", Role::Melee, Rule<&MeltdownMeleeWindow>, Family::Attack,
                  {"iron assembly meltdown step out action", "iron assembly rune of death action"});
    e.Block("iron assembly meltdown melee charge guard", Role::Melee, Rule<&MeltdownMeleeWindow>, Family::Charge);
    e.Block("iron assembly tank defensive hold", Role::Tank, Rule<&TankDefensiveHeld>, 0,
            IronAssemblyHeldTankDefensiveNames());
    e.Block("iron assembly disable tank face", Role::Any, Rule<&TankPinned>, Family::TankFace);
    e.Block("iron assembly tank walk hold", Role::Tank, Rule<&TankWalking>, Family::Reach);
    e.Block("iron assembly rune of power hold", Role::Ranged, Rule<&OnRuneOfPower>,
            Family::Flee | Family::RunAway | Family::Blink | Family::Disengage);
    e.Block("iron assembly rune of power behind hold", Role::Melee, Rule<&OnMeleeRune>, Family::SetBehind);
    e.Block("iron assembly rune of death behind guard", Role::Melee, Rule<&BehindMeetsRuneOfDeath>, Family::SetBehind);
    e.Block("iron assembly caster walk hold", Role::Ranged, Rule<&CasterWalking>, Family::Reach | Family::ReachHeal);
    e.Block("iron assembly healer stand", Role::Heal, Rule<&HealerStands>, Family::Reach);
    e.Block("iron assembly add dot hold", Role::NonTank, Rule<&AddDotHeld>, Family::DebuffOnAttacker);
    e.Block("iron assembly nature aspect hold", Role::Any, NatureHunter, 0,
            {"aspect of the viper", "aspect of the dragonhawk", "aspect of the hawk", "aspect of the monkey",
             "aspect of the cheetah", "aspect of the pack"});
    e.Block("iron assembly nature totem hold", Role::Any, Rule<&HoldsNatureTotem>, 0,
            {"wrath of air totem", "windfury totem", "set wrath of air totem", "set windfury totem",
             "set grounding totem"});

    e.Block("iron assembly melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});
    rows.KeepStandingWalk("iron assembly standing walk");

    e.Multiplier<RaidVeto>(Family::AnyAction, "iron assembly hold dps cooldowns", &HoldsDpsCooldown);
    e.Multiplier<RaidVeto>(Family::Spell, "iron assembly taunt guard", &HoldsTaunt);
    e.Multiplier<RaidVeto>(Family::Spell, "iron assembly area threat hold", &HoldsAreaThreat);

    e.Tick(TickIronAssembly);
    e.OnFightEnd(ResetIronAssemblyEncounter);
}
}

EncounterDefinition const& UldIronAssemblyDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_ASSEMBLY, BossStateGate, &DefineIronAssembly);
    return definition;
}
