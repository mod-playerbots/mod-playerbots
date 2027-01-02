/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ToCDefinitions.h"

#include "PlayerbotAI.h"
#include "RaidDefensive.h"
#include "Strategy.h"
#include "JaraxxusActions.h"
#include "ToCEncounterGate.h"
#include "JaraxxusDefensives.h"
#include "JaraxxusFlames.h"
#include "JaraxxusPortals.h"
#include "JaraxxusState.h"
#include "JaraxxusTanks.h"
#include "JaraxxusTargets.h"
#include "JaraxxusMultipliers.h"
#include "JaraxxusTriggers.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCJaraxxus;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool JaraxxusDpsTargetOwned(PlayerbotAI* botAI) { return GetJaraxxusDpsTarget(botAI) != nullptr; }

bool JaraxxusTankTargetOwned(PlayerbotAI* botAI)
{
    return JaraxxusMainTankHolds(botAI) || JaraxxusAssistTankHolds(botAI, 0) || JaraxxusAssistTankHolds(botAI, 1);
}

bool JaraxxusPortalHeld(PlayerbotAI* botAI) { return GetJaraxxusPortalToClear(botAI) != nullptr; }

void DefineJaraxxus(EncounterBuilder& e)
{
    e.Node<JaraxxusFelFireballInterruptibleTrigger, JaraxxusInterruptFelFireballAction>(ACTION_EMERGENCY + 9);

    e.Node<JaraxxusRaidCoverTrigger, JaraxxusCastRaidCoverAction>(ACTION_EMERGENCY + 8.6f);
    e.Node<JaraxxusPersonalDefensiveTrigger, JaraxxusCastPersonalDefensiveAction>(ACTION_EMERGENCY + 8.4f);
    e.Node<JaraxxusLegionFlameNearbyTrigger, JaraxxusAvoidLegionFlameAction>(ACTION_EMERGENCY + 8);
    e.Node<JaraxxusPinnedCastTrigger, JaraxxusBreakPinnedCastAction>(ACTION_EMERGENCY + 7);
    e.Node<JaraxxusPortalSpawnTrigger, JaraxxusLeavePortalAction>(ACTION_EMERGENCY + 6);
    e.Node<JaraxxusEngagedByMainTankTrigger, JaraxxusMainTankHoldBossAction>(ACTION_RAID + 5);
    e.Node<JaraxxusAddNeedsAssistTankTrigger, JaraxxusAssistTankHoldAddAction>(ACTION_RAID + 4);
    e.Node<JaraxxusSecondAddNeedsAssistTankTrigger, JaraxxusAssistTankHoldSecondAddAction>(ACTION_RAID + 3);
    e.Node<JaraxxusNetherPowerActiveTrigger, JaraxxusRemoveNetherPowerAction>(ACTION_RAID + 2);
    e.Node<JaraxxusDpsTargetTrigger, JaraxxusDpsTargetAction>(ACTION_RAID + 1);

    e.Node<JaraxxusIncinerateFleshOnRaidTrigger, JaraxxusHealIncinerateTargetAction>(ACTION_MEDIUM_HEAL + 5);

    e.Multiplier<JaraxxusControlTankMovementMultiplier>(Family::AnyMovement);
    e.LiveMultiplier<JaraxxusTauntGuardMultiplier>(Family::Spell);
    e.Multiplier<JaraxxusKissCastHoldMultiplier>(Family::Spell);
    e.Multiplier<JaraxxusAvoidAoeGuardMultiplier>(Family::AnyMovement);

    e.OwnTargeting("jaraxxus dps target guard", Role::Any, JaraxxusDpsTargetOwned, Family::DpsAssist);
    e.OwnTargeting("jaraxxus tank target guard", Role::Any, JaraxxusTankTargetOwned, Family::TankAssist);

    e.Block("jaraxxus portal hold", Role::Any, JaraxxusPortalHeld,
            Family::SetBehind | Family::RearFlank | Family::CombatFormationMove | Family::Follow |
                Family::MoveRandom | Family::Charge,
            {"reach melee"});
    e.Block("jaraxxus flame stand", Role::Any, JaraxxusFlameNear,
            Family::SetBehind | Family::RearFlank | Family::CombatFormationMove);
    e.Block("jaraxxus raid cover hold", Role::Any, JaraxxusRaidCoverHeld, 0, RaidCoverClassNodes());
    e.Block("jaraxxus magic button guard", Role::Any, JaraxxusMagicHitOnBot, 0, {"evasion", "deterrence"});

    e.Multiplier<JaraxxusThreatCapMultiplier>(Family::Spell | Family::Melee);

    e.Tick(&TickJaraxxus);
}
}

EncounterDefinition const& ToCJaraxxusDefinition()
{
    static EncounterDefinition const definition(static_cast<uint32>(ToCEncounter::Jaraxxus), ToCGate, &DefineJaraxxus);
    return definition;
}
