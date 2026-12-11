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
bool ShadronLive(PlayerbotAI* botAI) { return SoloDrakeFightLive(botAI->GetBot(), SoloDrake::Shadron); }

void DefineShadron(EncounterBuilder& e)
{
    e.Node(
        "shadron fissure",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeFissureTrigger(botAI, "shadron fissure", SoloDrake::Shadron); },
        "shadron avoid fissure",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeFissureDodgeAction(botAI, "shadron avoid fissure", SoloDrake::Shadron); },
        ACTION_EMERGENCY + 1, EncounterRow::Mover);
    e.Node(
        "shadron tank cooldown",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeTankCooldownTrigger(botAI, "shadron tank cooldown", SoloDrake::Shadron); },
        "shadron tank cooldown",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeTankCooldownAction(botAI, "shadron tank cooldown", SoloDrake::Shadron); },
        ACTION_RAID + 7);
    e.Node(
        "shadron main tank",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeMainTankTrigger(botAI, "shadron main tank", SoloDrake::Shadron); },
        "shadron main tank",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeMainTankAction(botAI, "shadron main tank", SoloDrake::Shadron); },
        ACTION_RAID + 4);
    e.Node(
        "shadron portal enter",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakePortalEnterTrigger(botAI, "shadron portal enter", SoloDrake::Shadron); },
        "shadron enter twilight portal",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakePortalAction(botAI, "shadron enter twilight portal", GoId::TwilightPortal); },
        ACTION_RAID + 1, EncounterRow::Mover);
    e.Node(
        "shadron realm exit",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeRealmExitTrigger(botAI, "shadron realm exit", SoloDrake::Shadron); },
        "shadron exit twilight portal",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakePortalAction(botAI, "shadron exit twilight portal", GoId::NormalPortal); },
        ACTION_RAID + 1, EncounterRow::Mover);
    e.Node(
        "shadron target",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeTargetTrigger(botAI, "shadron target", SoloDrake::Shadron); },
        "shadron attack target",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeAttackTargetAction(botAI, "shadron attack target", SoloDrake::Shadron); },
        ACTION_RAID);
    e.Node<ShadronMeleeBreathTrigger>("rear flank", ACTION_MOVE + 4);

    e.OwnTargeting("shadron targeting", Role::Dps, &DrakeTargetPicks<SoloDrake::Shadron>, Family::DpsAssist);
    e.LiveMultiplier<DrakeTankLockMultiplier>(Family::TankAssist | Family::Taunt | Family::AggressiveTarget |
                                                  Family::AttackAnything,
                                              "shadron tank lock", SoloDrake::Shadron);
    e.Block("shadron main tank defensives hold", Role::MainTank, &ShadronLive, 0, HeldTankDefensiveNames());
    e.Block("shadron mount hold", Role::Any, &ShadronLive, 0, {"check mount state"});

    e.Tick(TickShadron);
    e.OnFightEnd(ResetDrakesEncounter);
}
}

EncounterDefinition const& OsShadronDefinition()
{
    static EncounterDefinition const definition(OS_DATA_SHADRON, BossStateGate, &DefineShadron);
    return definition;
}
