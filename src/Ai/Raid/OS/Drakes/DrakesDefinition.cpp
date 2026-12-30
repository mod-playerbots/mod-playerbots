/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "DrakesFight.h"
#include "DrakesTriggers.h"
#include "OSDefinitions.h"
#include "RaidRows.h"
#include "RaidTankDefensive.h"
#include "Strategy.h"

using namespace OsDrakes;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr RaidEncounterRules::FamilyMask TANK_LOCKED =
    Family::TankAssist | Family::Taunt | Family::AggressiveTarget | Family::AttackAnything;

template <auto Decide, SoloDrake const& Drake>
auto For(Player* bot)
{
    return Decide(bot, Drake);
}

template <SoloDrake const& Drake>
uint32 TankButton(Player* bot)
{
    return DrakeTankButton(bot, Drake);
}

template <SoloDrake const& Drake>
bool HoldDrake(RaidTankAction& act, Player* bot)
{
    return TankDrake(act, bot, Drake);
}

template <SoloDrake const& Drake>
bool TankLock(Player* bot, Action* action, RaidSplashCache& /*splash*/)
{
    return VetoDrakeTank(bot, action, Drake);
}

template <SoloDrake const& Drake>
void Tick(PlayerbotAI* botAI)
{
    TickSoloDrake(botAI, Drake);
}

void DefineTenebron(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("tenebron healer left combat mode", When(&HealerLeftCombatMode<OS_DATA_TENEBRON>),
              "tenebron healer combat mode", Do(&OsEnterCombatMode), ACTION_EMERGENCY + 9);
    rows.Node("tenebron fissure", When(&For<&OnFissure, TENEBRON>), "tenebron avoid fissure",
              MoveTo(&For<&FissureEscape, TENEBRON>), ACTION_EMERGENCY + 1, EncounterRow::Mover);
    rows.Node("tenebron tank cooldown", WhenReady(&TankButton<TENEBRON>), "tenebron tank cooldown",
              Press(&TankButton<TENEBRON>), ACTION_RAID + 7);
    rows.Node("tenebron main tank", When(&For<&TankOffDrake, TENEBRON>), "tenebron main tank",
              Tank(&HoldDrake<TENEBRON>), ACTION_RAID + 4);
    rows.Node("tenebron target", WhenOffPick(&For<&DrakeTarget, TENEBRON>), "tenebron attack target",
              AttackPick(&For<&DrakeTarget, TENEBRON>), ACTION_RAID);
    e.Node<TenebronMeleeBreathTrigger>("rear flank", ACTION_MOVE + 4);

    e.OwnTargeting("tenebron targeting", Role::Dps, Rule<&For<&HasDrakeTarget, TENEBRON>>, Family::DpsAssist);
    e.LiveMultiplier<RaidVeto>(TANK_LOCKED, "tenebron tank lock", &TankLock<TENEBRON>);
    e.Block("tenebron main tank defensives hold", Role::MainTank, Rule<&For<&DrakeLive, TENEBRON>>, 0,
            HeldTankDefensiveNames());
    e.Block("tenebron healer combat mode keep", Role::Heal, Rule<&HealerWithoutTarget<OS_DATA_TENEBRON>>,
            Family::DropTarget);
    e.Block("tenebron mount hold", Role::Any, Rule<&For<&DrakeLive, TENEBRON>>, 0, {"check mount state"});

    e.Tick(&Tick<TENEBRON>);
    e.OnFightEnd(ResetDrakesEncounter);
}

void DefineShadron(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("shadron healer left combat mode", When(&HealerLeftCombatMode<OS_DATA_SHADRON>),
              "shadron healer combat mode", Do(&OsEnterCombatMode), ACTION_EMERGENCY + 9);
    rows.Node("shadron fissure", When(&For<&OnFissure, SHADRON>), "shadron avoid fissure",
              MoveTo(&For<&FissureEscape, SHADRON>), ACTION_EMERGENCY + 1, EncounterRow::Mover);
    rows.Node("shadron tank cooldown", WhenReady(&TankButton<SHADRON>), "shadron tank cooldown",
              Press(&TankButton<SHADRON>), ACTION_RAID + 7);
    rows.Node("shadron main tank", When(&For<&TankOffDrake, SHADRON>), "shadron main tank",
              Tank(&HoldDrake<SHADRON>), ACTION_RAID + 4);
    rows.Node("shadron portal enter", When(&For<&DrakeEntryPortal, SHADRON>), "shadron enter twilight portal",
              UsePortal(&For<&DrakeEntryPortal, SHADRON>), ACTION_RAID + 1, EncounterRow::Mover);
    rows.Node("shadron realm exit", When(&For<&DrakeExitPortal, SHADRON>), "shadron exit twilight portal",
              UsePortal(&For<&DrakeExitPortal, SHADRON>), ACTION_RAID + 1, EncounterRow::Mover);
    rows.Node("shadron target", WhenOffPick(&For<&DrakeTarget, SHADRON>), "shadron attack target",
              AttackPick(&For<&DrakeTarget, SHADRON>), ACTION_RAID);
    e.Node<ShadronMeleeBreathTrigger>("rear flank", ACTION_MOVE + 4);

    e.OwnTargeting("shadron targeting", Role::Dps, Rule<&For<&HasDrakeTarget, SHADRON>>, Family::DpsAssist);
    e.LiveMultiplier<RaidVeto>(TANK_LOCKED, "shadron tank lock", &TankLock<SHADRON>);
    e.Block("shadron main tank defensives hold", Role::MainTank, Rule<&For<&DrakeLive, SHADRON>>, 0,
            HeldTankDefensiveNames());
    e.Block("shadron healer combat mode keep", Role::Heal, Rule<&HealerWithoutTarget<OS_DATA_SHADRON>>,
            Family::DropTarget);
    e.Block("shadron mount hold", Role::Any, Rule<&For<&DrakeLive, SHADRON>>, 0, {"check mount state"});

    e.Tick(&Tick<SHADRON>);
    e.OnFightEnd(ResetDrakesEncounter);
}

void DefineVesperon(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("vesperon healer left combat mode", When(&HealerLeftCombatMode<OS_DATA_VESPERON>),
              "vesperon healer combat mode", Do(&OsEnterCombatMode), ACTION_EMERGENCY + 9);
    rows.Node("vesperon fissure", When(&For<&OnFissure, VESPERON>), "vesperon avoid fissure",
              MoveTo(&For<&FissureEscape, VESPERON>), ACTION_EMERGENCY + 1, EncounterRow::Mover);
    rows.Node("vesperon tank cooldown", WhenReady(&TankButton<VESPERON>), "vesperon tank cooldown",
              Press(&TankButton<VESPERON>), ACTION_RAID + 7);
    rows.Node("vesperon main tank", When(&For<&TankOffDrake, VESPERON>), "vesperon main tank",
              Tank(&HoldDrake<VESPERON>), ACTION_RAID + 4);
    rows.Node("vesperon portal enter", When(&For<&DrakeEntryPortal, VESPERON>), "vesperon enter twilight portal",
              UsePortal(&For<&DrakeEntryPortal, VESPERON>), ACTION_RAID + 1, EncounterRow::Mover);
    rows.Node("vesperon realm exit", When(&For<&DrakeExitPortal, VESPERON>), "vesperon exit twilight portal",
              UsePortal(&For<&DrakeExitPortal, VESPERON>), ACTION_RAID + 1, EncounterRow::Mover);
    rows.Node("vesperon target", WhenOffPick(&For<&DrakeTarget, VESPERON>), "vesperon attack target",
              AttackPick(&For<&DrakeTarget, VESPERON>), ACTION_RAID);
    e.Node<VesperonMeleeBreathTrigger>("rear flank", ACTION_MOVE + 4);

    e.OwnTargeting("vesperon targeting", Role::Dps, Rule<&For<&HasDrakeTarget, VESPERON>>, Family::DpsAssist);
    e.LiveMultiplier<RaidVeto>(TANK_LOCKED, "vesperon tank lock", &TankLock<VESPERON>);
    e.Block("vesperon main tank defensives hold", Role::MainTank, Rule<&For<&DrakeLive, VESPERON>>, 0,
            HeldTankDefensiveNames());
    e.Block("vesperon healer combat mode keep", Role::Heal, Rule<&HealerWithoutTarget<OS_DATA_VESPERON>>,
            Family::DropTarget);
    e.Block("vesperon mount hold", Role::Any, Rule<&For<&DrakeLive, VESPERON>>, 0, {"check mount state"});

    e.Tick(&Tick<VESPERON>);
    e.OnFightEnd(ResetDrakesEncounter);
}
}

EncounterDefinition const& OsDrakesTenebronDefinition()
{
    static EncounterDefinition const definition(OS_DATA_TENEBRON, BossStateGate, &DefineTenebron);
    return definition;
}

EncounterDefinition const& OsDrakesShadronDefinition()
{
    static EncounterDefinition const definition(OS_DATA_SHADRON, BossStateGate, &DefineShadron);
    return definition;
}

EncounterDefinition const& OsDrakesVesperonDefinition()
{
    static EncounterDefinition const definition(OS_DATA_VESPERON, BossStateGate, &DefineVesperon);
    return definition;
}
