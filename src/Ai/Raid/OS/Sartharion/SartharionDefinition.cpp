/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "OSDefinitions.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidResistAura.h"
#include "RaidRows.h"
#include "RaidTankDefensive.h"
#include "SartharionDefensives.h"
#include "SartharionHealing.h"
#include "SartharionMultipliers.h"
#include "SartharionRealm.h"
#include "SartharionStands.h"
#include "SartharionState.h"
#include "SartharionTanks.h"
#include "SartharionTargets.h"
#include "SartharionTriggers.h"
#include "SartharionWaves.h"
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

bool Active(Player* bot) { return ViewOf(bot).active; }
bool HasTarget(Player* bot) { return SartharionTarget(bot); }
bool OffTankInFight(Player* bot) { return Active(bot) && IsOffTank(bot); }
bool OffTankPlaced(Player* bot) { return OffTankInFight(bot) || OffTankAtPile(bot); }
bool TankPlaced(Player* bot) { return OffTankPlaced(bot) || MainTankOnBoss(bot); }
bool OffPlatform(Player* bot) { return MechanicOf(bot) == SartharionMechanic::OffPlatform; }
bool InWave(Player* bot) { return MechanicOf(bot) == SartharionMechanic::Tsunami; }
bool InFissure(Player* bot) { return MechanicOf(bot) == SartharionMechanic::Fissure; }

void DefineSartharion(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("sartharion healer left combat mode", When(&HealerLeftCombatMode<OS_DATA_SARTHARION>),
              "sartharion healer combat mode", Do(&OsEnterCombatMode), ACTION_EMERGENCY + 9);
    rows.Node("sartharion realm reengage", When(&ReengageTarget), "sartharion realm reengage", Do(&Reengage),
              ACTION_EMERGENCY + 9.5f);
    rows.Node("sartharion off platform", When(&OffPlatform), "sartharion return to platform", MoveTo(&PlatformReturn),
              ACTION_EMERGENCY + 2, EncounterRow::Mover);
    rows.Node("sartharion twilight fissure", When(&InFissure), "sartharion avoid twilight fissure",
              MoveTo(&FissureStep), ACTION_EMERGENCY + 1, EncounterRow::Mover);
    rows.Node("sartharion tsunami corridor", When(&InWave), "sartharion tsunami corridor", MoveTo(&WaveDodge),
              ACTION_EMERGENCY, EncounterRow::Mover);

    rows.Node("sartharion pull front", When(&StandsInPullFront), "sartharion pull front", MoveTo(&PullFrontExit),
              ACTION_RAID + 8, EncounterRow::Mover);
    rows.Node("sartharion main tank cooldown", WhenReady(&MainTankButton), "sartharion main tank cooldown",
              Press(&MainTankButton), ACTION_RAID + 7);
    rows.Node("sartharion offtank cooldown", WhenReady(&OffTankButton), "sartharion offtank cooldown",
              Press(&OffTankButton), ACTION_RAID + 7);
    rows.Node("sartharion realm defensive", WhenReady(&RealmButton), "sartharion realm defensive",
              Press(&RealmButton), ACTION_RAID + 7);
    rows.Node("sartharion guardian spirit due", When(&GuardianSpiritDue), "sartharion guardian spirit",
              Cast(SPELL_GUARDIAN_SPIRIT, &GuardianSpiritDue), ACTION_RAID + 7);
    rows.Node("sartharion tank shapeshift", When(&TankShapeshiftDue), "sartharion tank shapeshift",
              Do(&ShiftTankForm), ACTION_RAID + 6);
    rows.Node("sartharion drake landing", When(&DrakeLanding), "sartharion drake landing position",
              MoveTo(&DrakeLanding), ACTION_RAID + 5, EncounterRow::Mover);
    rows.Node("sartharion offtank hold", When(&OffTankHolds), "sartharion offtank hold", Tank(&HoldOffTank),
              ACTION_RAID + 4, EncounterRow::Mover);
    rows.Node("sartharion tranquilize", When(&TranquilizeTarget), "sartharion tranquilize enrage",
              Cast("tranquilizing shot", &TranquilizeTarget), ACTION_RAID + 3);
    rows.Node("sartharion redirect threat", When(&RedirectDue), "sartharion redirect threat",
              Redirect(&RedirectTank, &RedirectDump), ACTION_RAID + 2);
    rows.Node("sartharion beacon", When(&BeaconDue), "sartharion beacon on main tank",
              Cast(SPELL_BEACON_OF_LIGHT, &BeaconDue), ACTION_RAID + 2);
    rows.Node("sartharion demoralize due", When(&DemoralizeTarget), "sartharion demoralize",
              Cast("demoralizing shout", &DemoralizeTarget), ACTION_RAID + 2);
    rows.Node("sartharion main tank aura", When(&MainTankFireAuraMissing), "sartharion main tank aura",
              Cast("fire resistance aura", &Self), ACTION_RAID + 2);
    e.Node(
        "sartharion resistance aura",
        [](PlayerbotAI* botAI) -> Trigger*
        { return new RaidResistAuraTrigger(botAI, "sartharion resistance aura", SARTHARION_RESIST_AURA); },
        "sartharion raise resistance aura",
        [](PlayerbotAI* botAI) -> Action*
        { return new RaidRaiseResistAuraAction(botAI, "sartharion raise resistance aura", SARTHARION_RESIST_AURA); },
        ACTION_RAID + 2);
    rows.Node("sartharion main tank hold", When(&MainTankHolds), "sartharion main tank hold", Tank(&HoldMainTank),
              ACTION_RAID + 1, EncounterRow::Mover);
    rows.Node("sartharion raid hold", When(&RaidHold), "sartharion raid hold", MoveTo(&RaidHold), ACTION_RAID + 1,
              EncounterRow::Mover);
    rows.Node("sartharion portal enter", When(&TwilightPortalFor), "sartharion enter twilight portal",
              UsePortal(&DryEntryPortal), ACTION_RAID + 1, EncounterRow::Mover);
    rows.Node("sartharion realm exit", When(&LeavesRealm), "sartharion exit twilight portal",
              UsePortal(&DryExitPortal), ACTION_RAID + 1, EncounterRow::Mover);
    rows.Node("sartharion spike heal", When(&SpikeHealDue), "sartharion spike heal", Do(&CastSpikeHeal),
              ACTION_RAID + 0.6f);
    rows.Node("sartharion heal ahead", When(&HealAheadDue), "sartharion heal ahead", Do(&CastHealAhead),
              ACTION_RAID + 0.5f);
    rows.Node("sartharion target", WhenOffPick(&SartharionTarget), "sartharion attack target",
              AttackPick(&SartharionTarget, &HoldSwingsWhenBraked), ACTION_RAID);
    rows.Node("sartharion drake rear", When(&DrakeRear), "sartharion drake rear", MoveTo(&DrakeRear), ACTION_MOVE + 6,
              EncounterRow::Mover);
    rows.Node("sartharion flank", When(&FlankWalk), "sartharion flank", MoveTo(&FlankWalk), ACTION_MOVE + 5,
              EncounterRow::Mover);
    e.Node<SartharionMeleePositioningTrigger>("rear flank", ACTION_MOVE + 4);
    rows.Node("sartharion wave hot due", When(&WaveHotDue), "sartharion wave hot", Do(&CastWaveHot),
              ACTION_MEDIUM_HEAL + 0.9f);

    e.Block("sartharion realm wave wait", Role::Any, Rule<&RealmWaveWait>,
            CHASE_MOVERS | WANDER_MOVERS | Family::MoveOutOfCollision | Family::MoveOutOfEnemyContact, CHASE_NAMES);
    e.Block("sartharion wander hold", Role::Any, Rule<&Active>, WANDER_MOVERS);

    e.OwnTargeting("sartharion targeting", Role::Dps, Rule<&HasTarget>, Family::DpsAssist);
    e.LiveMultiplier<RaidVeto>(Family::TankAssist | Family::Taunt, "sartharion main tank target", &VetoMainTankTarget);
    e.LiveMultiplier<RaidVeto>(Family::Taunt | Family::TankAssist | Family::AggressiveTarget | Family::AttackAnything,
                             "sartharion off-tank boss lock", &VetoOffTankTaunts);

    e.Block("sartharion redirect owner", Role::Any, Rule<&Active>, 0,
            {"tricks of the trade on main tank", "misdirection on main tank", "os opener redirect"});

    e.Block("sartharion healer combat mode keep", Role::Heal, Rule<&HealerWithoutTarget<OS_DATA_SARTHARION>>,
            Family::DropTarget);
    e.Block("sartharion main tank target keep", Role::MainTank, Rule<&MainTankKeepsTarget>, Family::DropTarget);
    e.Block("sartharion main tank defensives hold", Role::MainTank, Rule<&Active>, 0, HeldTankDefensiveNames());
    e.Block("sartharion off-tank defensives hold", Role::Tank, Rule<&OffTankInFight>, 0, HeldTankDefensiveNames());
    e.Block("sartharion main tank wrath hold", Role::MainTank, Rule<&Active>, 0, {"avenging wrath"});
    e.Block("sartharion main tank threat first", Role::MainTank, Rule<&PullDragOpen>, 0,
            {"thunder clap", "demoralizing shout"});
    e.Block("sartharion deep freeze hold", Role::Dps, Rule<&PullDragOpen>, 0, {"deep freeze"});
    e.Block("sartharion main tank bubble hold", Role::MainTank, Rule<&Active>, 0, {"divine shield"});
    e.LiveMultiplier<RaidVeto>(Family::Spell, "sartharion main tank forbearance", &VetoForbearance);

    e.Block("sartharion beacon hold", Role::Heal, Rule<&BeaconOnMainTank>, 0, {"beacon of light on main tank"});
    e.Block("sartharion guardian spirit keep", Role::Heal, Rule<&GuardianSpiritKept>, 0,
            {"guardian spirit on party"});
    e.Block("sartharion resistance aura hold", Role::Any, &SartharionResistPaladinHolding, 0,
            {"devotion aura", "retribution aura", "concentration aura", "crusader aura", "sanctity aura",
             "fire resistance aura", "frost resistance aura", "shadow resistance aura"});
    e.Block("sartharion main tank aura hold", Role::MainTank, Rule<&MainTankFireAuraDuty>, 0,
            {"devotion aura", "retribution aura", "concentration aura", "crusader aura", "sanctity aura",
             "frost resistance aura", "shadow resistance aura"});
    e.Block("sartharion army hold", Role::Any, Rule<&ArmyHeldForWhelps>, 0, {"army of the dead"});

    e.Block("sartharion dodge movers hold", Role::Any, Rule<&DodgeLive>, CHASE_MOVERS, CHASE_NAMES);
    e.Block("sartharion wave leap hold", Role::Dps, Rule<&LeapHeldByWave>, Family::Charge, {"killing spree"});
    e.Block("sartharion drake front hold", Role::Dps, Rule<&DrakeLeadsIntoHisFront>, Family::Reach | Family::Charge,
            {"reach melee", "killing spree"});
    e.Block("sartharion stand walk hold", Role::Dps, Rule<&WalksToStand>, Family::Reach, CHASE_NAMES);
    e.OwnMovement("sartharion off-tank movement", Role::Tank, Rule<&OffTankPlaced>, Family::Attack);
    e.OwnMovement("sartharion main tank movement", Role::MainTank, Rule<&MainTankOnBoss>, Family::Attack);
    e.Block("sartharion tank charge hold", Role::Tank, Rule<&TankPlaced>, Family::Charge);
    e.Block("sartharion raid formation hold", Role::Ranged | Role::Heal, Rule<&Active>, FORMATION_MOVERS);
    e.Block("sartharion ranged melee hold", Role::Ranged, Rule<&Active>, Family::Charge, {"reach melee"});
    e.LiveMultiplier<RaidVeto>(Family::RearFlank | Family::SetBehind, "sartharion rear flank veto", &VetoRearFlank);

    e.LiveMultiplier<RaidVeto>(Family::Spell | Family::Melee, "sartharion threat brake", &VetoThreat);
    e.LiveMultiplier<RaidVeto>(Family::Spell, "sartharion whelp splash hold", &VetoWhelpSplash);
    e.LiveMultiplier<RaidVeto>(Family::Spell | Family::Melee, "sartharion healer torment hold", &VetoTormentedHealer);

    e.Block("sartharion tank caster form hold", Role::Tank, Rule<&Active>, 0, {"caster form"});
    e.Block("sartharion mount hold", Role::Any, Rule<&Active>, 0, {"check mount state"});
    e.Block("sartharion blink hold", Role::Any, Rule<&Active>, Family::Blink | Family::Disengage);
    e.Block("sartharion unclamped movers hold", Role::Any, Rule<&Active>,
            Family::AvoidAoe | Family::MoveOutOfCollision | Family::MoveOutOfEnemyContact);
    e.LiveMultiplier<RaidVeto>(GENERIC_MOVERS, "sartharion boss reach veto", &VetoBossReach);

    e.Exclusive("sartharion off platform first", Role::Any, Rule<&OffPlatform>, 0, {"sartharion return to platform"});
    e.Exclusive("sartharion tsunami first", Role::Any, Rule<&InWave>, 0, {"sartharion tsunami corridor"});
    e.Exclusive("sartharion fissure first", Role::Any, Rule<&InFissure>, Family::Melee,
                {"sartharion avoid twilight fissure", "sartharion attack target"});

    e.Tick(TickSartharion);
    e.OnFightEnd(ResetSartharionEncounter);
}
}

EncounterDefinition const& OsSartharionDefinition()
{
    static EncounterDefinition const definition(OS_DATA_SARTHARION, BossStateGate, &DefineSartharion);
    return definition;
}
