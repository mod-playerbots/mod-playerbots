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
bool VesperonLive(PlayerbotAI* botAI) { return SoloDrakeFightLive(botAI->GetBot(), SoloDrake::Vesperon); }

void DefineVesperon(EncounterBuilder& e)
{
    e.Node(
        "vesperon fissure",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeFissureTrigger(botAI, "vesperon fissure", SoloDrake::Vesperon); },
        "vesperon avoid fissure",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeFissureDodgeAction(botAI, "vesperon avoid fissure", SoloDrake::Vesperon); },
        ACTION_EMERGENCY + 1, EncounterRow::Mover);
    e.Node(
        "vesperon tank cooldown",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeTankCooldownTrigger(botAI, "vesperon tank cooldown", SoloDrake::Vesperon); },
        "vesperon tank cooldown",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeTankCooldownAction(botAI, "vesperon tank cooldown", SoloDrake::Vesperon); },
        ACTION_RAID + 7);
    e.Node(
        "vesperon main tank",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeMainTankTrigger(botAI, "vesperon main tank", SoloDrake::Vesperon); },
        "vesperon main tank",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeMainTankAction(botAI, "vesperon main tank", SoloDrake::Vesperon); },
        ACTION_RAID + 4);
    e.Node(
        "vesperon portal enter",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakePortalEnterTrigger(botAI, "vesperon portal enter", SoloDrake::Vesperon); },
        "vesperon enter twilight portal",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakePortalAction(botAI, "vesperon enter twilight portal", GoId::TwilightPortal); },
        ACTION_RAID + 1, EncounterRow::Mover);
    e.Node(
        "vesperon realm exit",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeRealmExitTrigger(botAI, "vesperon realm exit", SoloDrake::Vesperon); },
        "vesperon exit twilight portal",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakePortalAction(botAI, "vesperon exit twilight portal", GoId::NormalPortal); },
        ACTION_RAID + 1, EncounterRow::Mover);
    e.Node(
        "vesperon target",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new DrakeTargetTrigger(botAI, "vesperon target", SoloDrake::Vesperon); },
        "vesperon attack target",
        [](PlayerbotAI* botAI) -> Action*
        { return new DrakeAttackTargetAction(botAI, "vesperon attack target", SoloDrake::Vesperon); },
        ACTION_RAID);
    e.Node<VesperonMeleeBreathTrigger>("rear flank", ACTION_MOVE + 4);

    e.OwnTargeting("vesperon targeting", Role::Dps, &DrakeTargetPicks<SoloDrake::Vesperon>, Family::DpsAssist);
    e.LiveMultiplier<DrakeTankLockMultiplier>(Family::TankAssist | Family::Taunt | Family::AggressiveTarget |
                                                  Family::AttackAnything,
                                              "vesperon tank lock", SoloDrake::Vesperon);
    e.Block("vesperon main tank defensives hold", Role::MainTank, &VesperonLive, 0, HeldTankDefensiveNames());
    e.Block("vesperon mount hold", Role::Any, &VesperonLive, 0, {"check mount state"});

    e.Tick(TickVesperon);
    e.OnFightEnd(ResetDrakesEncounter);
}
}

EncounterDefinition const& OsVesperonDefinition()
{
    static EncounterDefinition const definition(OS_DATA_VESPERON, BossStateGate, &DefineVesperon);
    return definition;
}
