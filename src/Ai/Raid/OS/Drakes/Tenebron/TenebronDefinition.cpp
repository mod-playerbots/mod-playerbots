/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSDefinitions.h"

#include "DrakesActions.h"
#include "DrakesMultipliers.h"
#include "DrakesState.h"
#include "DrakesTargets.h"
#include "DrakesTriggers.h"
#include "PlayerbotAI.h"
#include "RaidTankDefensive.h"
#include "Strategy.h"

using namespace OsDrakes;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool TenebronLive(PlayerbotAI* botAI) { return SoloDrakeFightLive(botAI->GetBot(), SoloDrake::Tenebron); }

void DefineTenebron(EncounterBuilder& e)
{
    e.Node(
        "tenebron fissure",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeFissureTrigger(botAI, "tenebron fissure", SoloDrake::Tenebron); },
        "tenebron avoid fissure",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeFissureDodgeAction(botAI, "tenebron avoid fissure", SoloDrake::Tenebron); },
        ACTION_EMERGENCY + 1, EncounterRow::Mover);
    e.Node(
        "tenebron tank cooldown",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeTankCooldownTrigger(botAI, "tenebron tank cooldown", SoloDrake::Tenebron); },
        "tenebron tank cooldown",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeTankCooldownAction(botAI, "tenebron tank cooldown", SoloDrake::Tenebron); },
        ACTION_RAID + 7);
    e.Node(
        "tenebron main tank",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeMainTankTrigger(botAI, "tenebron main tank", SoloDrake::Tenebron); },
        "tenebron main tank",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeMainTankAction(botAI, "tenebron main tank", SoloDrake::Tenebron); },
        ACTION_RAID + 4);
    e.Node(
        "tenebron target",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeTargetTrigger(botAI, "tenebron target", SoloDrake::Tenebron); },
        "tenebron attack target",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeAttackTargetAction(botAI, "tenebron attack target", SoloDrake::Tenebron); },
        ACTION_RAID);
    e.Node<TenebronMeleeBreathTrigger>("rear flank", ACTION_MOVE + 4);

    e.OwnTargeting("tenebron targeting", Role::Dps, &DrakeTargetPicks<SoloDrake::Tenebron>, Family::DpsAssist);
    e.LiveMultiplier<DrakeTankLockMultiplier>(Family::TankAssist | Family::Taunt | Family::AggressiveTarget |
                                                  Family::AttackAnything,
                                              "tenebron tank lock", SoloDrake::Tenebron);
    e.Block("tenebron main tank defensives hold", Role::MainTank, &TenebronLive, 0, HeldTankDefensiveNames());
    e.Block("tenebron mount hold", Role::Any, &TenebronLive, 0, {"check mount state"});

    e.Tick(TickTenebron);
    e.OnFightEnd(ResetDrakesEncounter);
}
}

EncounterDefinition const& OsTenebronDefinition()
{
    static EncounterDefinition const definition(OS_DATA_TENEBRON, BossStateGate, &DefineTenebron);
    return definition;
}
