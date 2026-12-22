/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSDefinitions.h"

#include "PlayerbotAI.h"
#include "RaidResistAura.h"
#include "RaidTankDefensive.h"
#include "SartharionActions.h"
#include "SartharionCommon.h"
#include "SartharionDefensives.h"
#include "SartharionDodges.h"
#include "SartharionHealing.h"
#include "SartharionMultipliers.h"
#include "SartharionRealm.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "SartharionTargets.h"
#include "SartharionTriggers.h"
#include "SartharionTsunami.h"
#include "SartharionWindows.h"
#include "Strategy.h"

using namespace OsSartharion;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr RaidEncounterRules::FamilyMask FORMATION_MOVERS =
    Family::CombatFormationMove | Family::TankFace | Family::SetBehind | Family::Follow;
constexpr RaidEncounterRules::FamilyMask CHASE_MOVERS =
    FORMATION_MOVERS | Family::ReachHeal | Family::Charge | Family::RearFlank;
constexpr RaidEncounterRules::FamilyMask GENERIC_MOVERS = CHASE_MOVERS | Family::Reach;
constexpr RaidEncounterRules::FamilyMask WANDER_MOVERS = Family::MoveRandom | Family::RunAway | Family::Flee;

std::vector<std::string> const CHASE_NAMES = {"reach melee", "reach spell"};

bool EncounterActive(PlayerbotAI* botAI) { return SartharionSnapshotFor(botAI).encounterActive; }
bool DodgeLive(PlayerbotAI* botAI) { return SartharionSnapshotFor(botAI).dodgeLive; }
bool OffTankInFight(PlayerbotAI* botAI) { return EncounterActive(botAI) && IsOffTank(botAI->GetBot()); }
bool OffTankHolds(PlayerbotAI* botAI) { return OffTankInFight(botAI) || OffTankAtPile(botAI->GetBot()); }
bool InRealmWaitingOutWave(PlayerbotAI* botAI) { return TwilightRealmWaveWait(botAI->GetBot()); }

bool MainTankOnBoss(PlayerbotAI* botAI)
{
    SartharionSnapshot const& state = SartharionSnapshotFor(botAI);
    return state.encounterActive && state.boss &&
           (botAI->GetBot()->IsWithinMeleeRange(state.boss) || !MainTankDragDone(botAI->GetBot()));
}

bool TankHeldInPlace(PlayerbotAI* botAI) { return OffTankHolds(botAI) || MainTankOnBoss(botAI); }

bool OffPlatformLive(PlayerbotAI* botAI) { return LiveMechanic(botAI) == SartharionMechanic::OffPlatform; }
bool TsunamiLive(PlayerbotAI* botAI) { return LiveMechanic(botAI) == SartharionMechanic::Tsunami; }
bool FissureLive(PlayerbotAI* botAI) { return LiveMechanic(botAI) == SartharionMechanic::Fissure; }

void DefineSartharion(EncounterBuilder& e)
{
    e.Node<SartharionRealmReengageTrigger, SartharionRealmReengageAction>(ACTION_EMERGENCY + 9.5f);
    e.Node<SartharionOffPlatformTrigger, SartharionReturnToPlatformAction>(ACTION_EMERGENCY + 2, EncounterRow::Mover);
    e.Node<SartharionTwilightFissureTrigger, SartharionAvoidTwilightFissureAction>(ACTION_EMERGENCY + 1,
                                                                                   EncounterRow::Mover);
    e.Node<SartharionTsunamiCorridorTrigger, SartharionTsunamiCorridorAction>(ACTION_EMERGENCY, EncounterRow::Mover);

    e.Node<SartharionMainTankCooldownTrigger, SartharionMainTankCooldownAction>(ACTION_RAID + 7);
    e.Node<SartharionOffTankCooldownTrigger, SartharionOffTankCooldownAction>(ACTION_RAID + 7);
    e.Node<SartharionRealmDefensiveTrigger, SartharionRealmDefensiveAction>(ACTION_RAID + 7);
    e.Node<SartharionGuardianSpiritTrigger, SartharionGuardianSpiritAction>(ACTION_RAID + 7);
    e.Node<SartharionTankShapeshiftTrigger, SartharionTankShapeshiftAction>(ACTION_RAID + 6);
    e.Node<SartharionDrakeLandingTrigger, SartharionDrakeLandingPositionAction>(ACTION_RAID + 5, EncounterRow::Mover);
    e.Node<SartharionOffTankHoldTrigger, SartharionOffTankHoldAction>(ACTION_RAID + 4, EncounterRow::Mover);
    e.Node<SartharionTranquilizeTrigger, SartharionTranquilizeEnrageAction>(ACTION_RAID + 3);
    e.Node<SartharionRedirectThreatTrigger, SartharionRedirectThreatAction>(ACTION_RAID + 2);
    e.Node<SartharionBeaconTrigger, SartharionBeaconAction>(ACTION_RAID + 2);
    e.Node<SartharionDemoralizeTrigger, SartharionDemoralizeAction>(ACTION_RAID + 2);
    e.Node<SartharionMainTankAuraTrigger, SartharionMainTankAuraAction>(ACTION_RAID + 2);
    e.Node(
        "sartharion resistance aura",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new RaidResistAuraTrigger(botAI, "sartharion resistance aura", SARTHARION_RESIST_AURA); },
        "sartharion raise resistance aura",
        [](PlayerbotAI* botAI) -> Action*
        { return new RaidRaiseResistAuraAction(botAI, "sartharion raise resistance aura", SARTHARION_RESIST_AURA); },
        ACTION_RAID + 2);
    e.Node<SartharionMainTankHoldTrigger, SartharionMainTankHoldAction>(ACTION_RAID + 1, EncounterRow::Mover);
    e.Node<SartharionRaidHoldTrigger, SartharionRaidHoldAction>(ACTION_RAID + 1, EncounterRow::Mover);
    e.Node<SartharionPortalEnterTrigger, SartharionEnterTwilightPortalAction>(ACTION_RAID + 1, EncounterRow::Mover);
    e.Node<SartharionRealmExitTrigger, SartharionExitTwilightPortalAction>(ACTION_RAID + 1, EncounterRow::Mover);
    e.Node<SartharionTargetTrigger, SartharionAttackTargetAction>(ACTION_RAID);
    e.Node<SartharionDrakeRearTrigger, SartharionDrakeRearAction>(ACTION_MOVE + 6, EncounterRow::Mover);
    e.Node<SartharionFlankTrigger, SartharionFlankAction>(ACTION_MOVE + 5, EncounterRow::Mover);
    e.Node<SartharionMeleePositioningTrigger>("rear flank", ACTION_MOVE + 4);
    e.Node<SartharionWaveHotTrigger, SartharionWaveHotAction>(ACTION_MEDIUM_HEAL + 0.9f);

    e.Block("sartharion realm wave wait", Role::Any, InRealmWaitingOutWave,
            CHASE_MOVERS | WANDER_MOVERS | Family::MoveOutOfCollision | Family::MoveOutOfEnemyContact, CHASE_NAMES);

    e.Block("sartharion wander hold", Role::Any, EncounterActive, WANDER_MOVERS);

    e.OwnTargeting("sartharion targeting", Role::Dps, &SartharionTargetPicks, Family::DpsAssist);
    e.LiveMultiplier<SartharionMainTankTargetMultiplier>(Family::TankAssist | Family::Taunt);
    e.LiveMultiplier<SartharionOffTankBossMultiplier>(Family::Taunt | Family::TankAssist |
                                                      Family::AggressiveTarget | Family::AttackAnything);

    e.Block("sartharion redirect owner", Role::Any, EncounterActive, 0,
            {"tricks of the trade on main tank", "misdirection on main tank", "os opener redirect"});

    e.Block("sartharion main tank target keep", Role::MainTank, &MainTankKeepsTarget, Family::DropTarget);

    e.Block("sartharion main tank defensives hold", Role::MainTank, EncounterActive, 0, HeldTankDefensiveNames());
    e.Block("sartharion off-tank defensives hold", Role::Tank, OffTankInFight, 0, HeldTankDefensiveNames());
    e.Block("sartharion main tank wrath hold", Role::MainTank, EncounterActive, 0, {"avenging wrath"});
    e.Block("sartharion main tank bubble hold", Role::MainTank, EncounterActive, 0, {"divine shield"});
    e.LiveMultiplier<SartharionMainTankForbearanceMultiplier>(Family::Spell);

    e.Block("sartharion beacon hold", Role::Heal, &BeaconOnMainTank, 0, {"beacon of light on main tank"});

    e.Block("sartharion guardian spirit keep", Role::Heal, &GuardianSpiritKept, 0, {"guardian spirit on party"});

    e.Block("sartharion resistance aura hold", Role::Any, &SartharionResistPaladinHolding, 0,
            {"devotion aura", "retribution aura", "concentration aura", "crusader aura", "sanctity aura",
             "fire resistance aura", "frost resistance aura", "shadow resistance aura"});

    e.Block("sartharion main tank aura hold", Role::MainTank, &MainTankFireAuraDuty, 0,
            {"devotion aura", "retribution aura", "concentration aura", "crusader aura", "sanctity aura",
             "frost resistance aura", "shadow resistance aura"});

    e.Block("sartharion army hold", Role::Any, &ArmyHeldForWhelps, 0, {"army of the dead"});

    e.Block("sartharion dodge movers hold", Role::Any, DodgeLive, CHASE_MOVERS, CHASE_NAMES);

    e.Block("sartharion wave leap hold", Role::Dps, &LeapHeldByWave, Family::Charge, {"killing spree"});

    e.OwnMovement("sartharion off-tank movement", Role::Tank, OffTankHolds, Family::Attack);

    e.OwnMovement("sartharion main tank movement", Role::MainTank, MainTankOnBoss, Family::Attack);

    e.Block("sartharion tank charge hold", Role::Tank, TankHeldInPlace, Family::Charge);

    e.Block("sartharion raid formation hold", Role::Ranged | Role::Heal, EncounterActive, FORMATION_MOVERS);

    e.LiveMultiplier<SartharionRearFlankMultiplier>(Family::RearFlank | Family::SetBehind);

    e.LiveMultiplier<SartharionThreatBrakeMultiplier>(Family::Spell | Family::Melee);

    e.LiveMultiplier<SartharionWhelpSplashMultiplier>(Family::Spell);

    e.LiveMultiplier<SartharionHealerTormentMultiplier>(Family::Spell | Family::Melee);

    e.Block("sartharion tank caster form hold", Role::Tank, EncounterActive, 0, {"caster form"});

    e.Block("sartharion mount hold", Role::Any, EncounterActive, 0, {"check mount state"});

    e.Block("sartharion blink hold", Role::Any, EncounterActive, Family::Blink | Family::Disengage);

    e.Block("sartharion unclamped movers hold", Role::Any, EncounterActive,
            Family::AvoidAoe | Family::MoveOutOfCollision | Family::MoveOutOfEnemyContact);

    e.LiveMultiplier<SartharionBossReachMultiplier>(GENERIC_MOVERS);

    e.Exclusive("sartharion off platform first", Role::Any, OffPlatformLive, 0,
                {SartharionReturnToPlatformAction::Name});
    e.Exclusive("sartharion tsunami first", Role::Any, TsunamiLive, 0, {SartharionTsunamiCorridorAction::Name});
    e.Exclusive("sartharion fissure first", Role::Any, FissureLive, Family::Melee,
                {SartharionAvoidTwilightFissureAction::Name, SartharionAttackTargetAction::Name});

    e.Tick(TickSartharion);
    e.OnFightEnd(ResetSartharionEncounter);
}
}

EncounterDefinition const& OsSartharionDefinition()
{
    static EncounterDefinition const definition(OS_BOSS_SARTHARION, BossStateGate, &DefineSartharion);
    return definition;
}
