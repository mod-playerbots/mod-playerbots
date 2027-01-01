/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BossAuraActions.h"
#include "BossAuraTriggers.h"
#include "BossResistanceMultipliers.h"
#include "RaidDifficulty.h"
#include "Strategy.h"
#include "ThorimArena.h"
#include "ThorimBalcony.h"
#include "ThorimCamp.h"
#include "ThorimColossus.h"
#include "ThorimCooldowns.h"
#include "ThorimFrostAura.h"
#include "ThorimGauntlet.h"
#include "ThorimHands.h"
#include "ThorimHealing.h"
#include "ThorimLateHolds.h"
#include "ThorimLightning.h"
#include "ThorimOpening.h"
#include "ThorimPets.h"
#include "ThorimPredict.h"
#include "ThorimRing.h"
#include "ThorimSquads.h"
#include "ThorimStands.h"
#include "ThorimStartPack.h"
#include "ThorimState.h"
#include "ThorimTanks.h"
#include "ThorimTargets.h"
#include "ThorimVetoes.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"

using namespace UldThorim;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr RaidEncounterRules::FamilyMask DPS_PICKERS =
    Family::DpsAssist | Family::DpsAoe | Family::AggressiveTarget | Family::AttackAnything | Family::AttackLeastHp;

constexpr RaidEncounterRules::FamilyMask PICKERS = DPS_PICKERS | Family::TankAssist;

constexpr RaidEncounterRules::FamilyMask TARGET_WALKS = Family::Attack | Family::Reach | Family::ReachHeal;

constexpr float GIANT_COOLDOWN_PRIORITY = ACTION_MOVE - 1.0f;

bool KeepsWalk(Player* bot)
{
    return WalkGoesOn(bot) &&
           (IsRaid25Man(bot) || !ThorimSplitActive(bot) || GetThorimSquad(bot) != ThorimSquad::Arena);
}

bool PickingFor(Player* bot) { return AiOf(bot)->GetState() == BOT_STATE_COMBAT && !PartOf(bot).heals; }

bool TankPicked(Player* bot) { return PickingFor(bot) && ThorimPhase2Active(bot); }

bool DpsPicked(Player* bot) { return PickingFor(bot) && (ThorimHasDpsTarget(bot) || ThorimSplitActive(bot)); }

bool Phase2DpsPicked(Player* bot) { return ThorimPhase2Active(bot) && DpsPicked(bot); }

bool ColossusHeld(Player* bot) { return ThorimGauntletColossusHeld(bot) != nullptr; }

bool GiantHeld(Player* bot) { return ThorimGauntletGiantHeld(bot) != nullptr; }

bool NearThorimArena(Player* bot)
{
    return bot->GetExactDist(ULDUAR_THORIM_NEAR_ARENA_CENTER) <= ULDUAR_THORIM_ENCOUNTER_PROXIMITY;
}

void DefineThorim(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    e.BetweenPulls(&Rule<&NearThorimArena>,
                   [](EncounterBuilder& s)
                   {
                       s.Node(
                           "thorim nature resistance trigger",
                           [](PlayerbotAI* botAI) -> Trigger*
                           { return new BossNatureResistanceTrigger(botAI, "thorim"); },
                           "thorim nature resistance action",
                           [](PlayerbotAI* botAI) -> Action*
                           { return new BossNatureResistanceAction(botAI, "thorim"); },
                           ACTION_RAID);
                   });
    rows.Node("thorim unbalancing strike swap trigger", When(&IsThorimStrikeSwapDue),
              "thorim unbalancing strike swap action", Tank(&TakeThorimOnStrike), ACTION_RAID + 2);
    rows.Node("thorim tank pickup trigger", When(&IsThorimTankPickupDue), "thorim tank pickup action",
              Tank(&PickThorimUp), ACTION_RAID + 2);
    rows.Node("thorim threat redirect trigger", When(&IsThorimRedirectDue), "thorim threat redirect action",
              Redirect(&ThorimRedirectTank, [](Player*) -> Unit* { return nullptr; }), ACTION_RAID + 1);
    rows.Node("thorim waiting tank swing trigger", When(&ThorimWaitingTankSwings),
              "thorim waiting tank stop swing action",
              Do([](Player* bot) { return ThorimWaitingTankSwings(bot) && bot->AttackStop(); }), ACTION_RAID + 1);
    rows.Node("thorim dps priority trigger", When(&IsThorimDpsPriorityDue), "thorim dps priority action",
              Tank(&AttackDpsPick), ACTION_RAID);
    rows.Node("thorim spike heal trigger", When(&ThorimSpikeHealDue), "thorim spike heal action",
              Do(&CastThorimSpikeHeal), ACTION_CRITICAL_HEAL + 14);
    rows.Node("thorim heal ahead trigger", When(&ThorimHealAheadDue), "thorim heal ahead action",
              Do(&CastThorimHealAhead), ACTION_CRITICAL_HEAL + 13);
    rows.Node("thorim strike heal trigger", When(&ThorimStrikeHealDue), "thorim strike heal action",
              Do(&CastThorimStrikeHeal), ACTION_CRITICAL_HEAL + 12);
    rows.Node("thorim slow dispel trigger", When(&ThorimSlowDispelTarget), "thorim slow dispel action",
              Do(&CastThorimSlowDispel), ACTION_CRITICAL_HEAL + 11);
    rows.Node("thorim innervate trigger", When(&ThorimInnervateTarget), "thorim innervate action",
              Do(&CastThorimInnervate), ACTION_HIGH + 9);
    rows.Node("thorim frost aura trigger", When(&ThorimFrostAuraDue), "thorim frost aura action",
              Do(&RaiseThorimFrostAura), ACTION_RAID);
    rows.Node("thorim pet leash trigger", When(&ThorimPetLeashDue), "thorim pet leash action", Do(&LeashThorimPets),
              ACTION_RAID);

    rows.Node("thorim gauntlet positioning trigger", When(&IsThorimGauntletFollowDue),
              "thorim gauntlet positioning action", Walk(&FollowThroughGauntlet), ACTION_RAID);
    rows.Node("thorim gauntlet lever trigger", When(&IsThorimLeverDue), "thorim gauntlet lever action",
              Walk(&PullLever), ACTION_RAID + 1);
    rows.Node("thorim gauntlet lead trigger", When(&IsThorimGauntletLeadDue), "thorim gauntlet lead action",
              Walk(&LeadThroughGauntlet), ACTION_RAID + 1);
    rows.Node("thorim giant sight trigger", When(&ThorimGiantSightStep), "thorim giant sight step action",
              Walk(&StepIntoGiantSight), ACTION_RAID + 1);
    rows.Node("thorim pack seek trigger", When(&IsThorimPackSeekDue), "thorim pack seek action",
              Walk(&WalkToStrayPackMob), ACTION_RAID + 1);
    rows.Node("thorim giant cooldown trigger", When(&GetThorimGiantCooldown), "thorim giant cooldown action",
              Do(&BurnThorimGiant), GIANT_COOLDOWN_PRIORITY);
    rows.Node("thorim balcony advance trigger", When(&IsThorimBalconyAdvanceDue), "thorim balcony advance action",
              Walk(&AdvanceOnBalcony), ACTION_RAID + 2);

    rows.Node("thorim arena positioning trigger", When(&ThorimArenaWalk), "thorim arena positioning action",
              Walk(&WalkToArenaAnchor), ACTION_RAID);
    e.BetweenPulls(&Rule<&NearThorimArena>,
                   [](EncounterBuilder& s)
                   {
                       RaidRowBuilder rows(s);
                       rows.Node("thorim fall from floor trigger", When(&ThorimFellThroughFloor),
                                 "thorim fall from floor action", Do(&ReturnToLeader), ACTION_RAID + 1);
                   });
    rows.Node("thorim phase 2 positioning trigger", When(&ThorimPhase2Walk), "thorim phase 2 positioning action",
              Walk(&WalkToPhase2Spot), ACTION_RAID);
    rows.Node("thorim sif blizzard trigger", When(&IsThorimSifBlizzardDue), "thorim sif blizzard action",
              LeaveThorimBlizzard(), ACTION_RAID + 3);
    rows.Node("thorim unreachable trigger", When(&ThorimUnreachableStep), "thorim unreachable step action",
              Walk(&StepBackIntoReach), ACTION_RAID + 3);
    rows.Node("thorim charged orb trigger", When(&ThorimChargedOrbEscape), "thorim charged orb action",
              Walk(&LeaveOrbField), ACTION_RAID + 4);
    rows.Node("thorim orb edge trigger", When(&ThorimOrbEdgeWalk), "thorim orb edge action", Walk(&WalkToOrbEdge),
              ACTION_RAID);
    rows.Node("thorim personal defensive trigger", When(&ThorimPersonalDefensive),
              "thorim cast personal defensive action", Do(&CastThorimPersonalDefensive), ACTION_RAID + 4);
    rows.Node("thorim late hold cooldown trigger", When(&ThorimLateHoldCooldownDue),
              "thorim late hold cooldown action", Do(&CastThorimLateHoldCooldown), ACTION_RAID + 4);
    rows.Node("thorim late hold external trigger", When(&ThorimLateHoldExternalTarget),
              "thorim late hold external action", Do(&CastThorimLateHoldExternal), ACTION_RAID + 4);
    rows.Node("thorim hand of sacrifice trigger", When(&ThorimHandTarget), "thorim hand of sacrifice action",
              Do(&CastThorimHand), ACTION_EMERGENCY + 4);

    rows.Node("thorim runic smash trigger", When(&ThorimRunicSmashDodgeIndex), "thorim runic smash action",
              Walk(&DodgeRunicSmash), ACTION_RAID + 3);
    rows.Node("thorim smash line trigger", When(&ThorimSmashLineWalk), "thorim smash line action",
              Walk(&WalkAlongSmashLine), ACTION_RAID + 1);
    rows.Node("thorim runic barrier bail trigger", When(&IsThorimBarrierBailDue), "thorim runic barrier bail action",
              BailFromRunicBarrier(), ACTION_RAID + 2);
    rows.Node("thorim arena leash trigger", When(&ThorimArenaLeashBreached), "thorim arena leash action",
              Walk(&ReturnToArena), ACTION_RAID + 5);
    rows.Node("thorim rim drop trigger", When(&ThorimRimDrop), "thorim rim drop action", Walk(&DropFromRim),
              ACTION_RAID + 6);

    e.BetweenPulls(&Rule<&ThorimFollowMasterStripped>,
                   [](EncounterBuilder& s)
                   {
                       RaidRowBuilder rows(s);
                       rows.Node("thorim reset encounter state trigger", When(&ThorimFollowMasterRestoreDue),
                                 "thorim reset encounter state action", Do(&RestoreThorimFollow), ACTION_RAID);
                   });

    e.Multiplier<ThorimVeto>(Family::Melee | Family::Reach | Family::ReachHeal, "thorim runic barrier",
                             &ThorimBarrierHeld);

    e.OwnTargeting("thorim disable automatic targeting", Role::Tank, &Rule<&TankPicked>, PICKERS);
    e.OwnTargeting("thorim disable automatic targeting", Role::NonTank, &Rule<&DpsPicked>, DPS_PICKERS);
    e.OwnTargeting("thorim disable automatic targeting", Role::NonTank, &Rule<&Phase2DpsPicked>, Family::TankAssist);

    e.OwnMovement("thorim movement guard", Role::Any, &Rule<&ThorimMeleeRingSettled>, TARGET_WALKS,
                  {"thorim phase 2 positioning action", "thorim balcony advance action", "thorim sif blizzard action",
                   "thorim unreachable step action"});
    e.Block("thorim ring aoe hold", Role::Any, &Rule<&ThorimRingMeleeOnFloor>, Family::AvoidAoe);
    e.Block("thorim camp lit orb hold", Role::Any, &Rule<&ThorimCampUnderLitOrb>, Family::AvoidAoe | Family::Flee);
    e.Block("thorim camp cone hold", Role::Any, &Rule<&ThorimCampInLitCone>, Family::Reach | Family::ReachHeal);
    e.Block("thorim ring blizzard step", Role::Any, &Rule<&ThorimRingSteppedOut>, Family::Reach | Family::Charge);
    e.Block("thorim ring chain wait", Role::Any, &Rule<&ThorimRingWaitingOnChain>, Family::Reach | Family::Charge);
    e.Block("thorim killing spree hold", Role::Any, &Rule<&ThorimKillingSpreeHeld>, 0, {"killing spree"});

    e.OwnMovement("thorim tank anchor guard", Role::Tank, &Rule<&ThorimTankOnAnchor>, TARGET_WALKS,
                  {"thorim phase 2 positioning action", "thorim balcony advance action",
                   "thorim unreachable step action"});
    e.Block("thorim tank face hold", Role::Tank, &Rule<&ThorimPhase2Active>, Family::TankFace);
    e.Block("thorim tank tow hold", Role::Tank, &Rule<&ThorimTankTowing>, Family::Reach | Family::Charge);
    e.Block("thorim waiting tank charge hold", Role::Tank, &Rule<&ThorimTankBoundForOffTankSpot>, Family::Charge);
    e.Multiplier<ThorimVeto>(Family::Melee | Family::Spell, "thorim waiting tank hold", &ThorimWaitingTankHeld);

    e.Exclusive("thorim arena leash", Role::Any, &Rule<&ThorimArenaLeashBreached>, Family::AvoidAoe | PICKERS,
                {"thorim arena leash action", "thorim arena positioning action", "thorim charged orb action",
                 "thorim sif blizzard action", "thorim dps priority action", "thorim rim drop action"});

    e.Multiplier<ThorimVeto>(TARGET_WALKS, "thorim arena target guard", &ThorimArenaTargetGuarded);
    e.Block("thorim orb reach hold", Role::Melee, &Rule<&ThorimOrbReachHeld>, Family::Reach);
    e.Block("thorim orb behind hold", Role::Melee, &Rule<&ThorimOrbBehindHeld>, Family::SetBehind);
    e.Block("thorim melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});
    e.Block("thorim healer spell walk hold", Role::Heal, &Rule<&ThorimPhase2Active>, 0, {"reach spell"});

    e.OwnMovement("thorim arena anchor guard", Role::Any, &Rule<&ThorimArenaAnchorSettled>,
                  TARGET_WALKS | Family::AvoidAoe,
                  {"thorim arena positioning action", "thorim arena leash action", "thorim charged orb action",
                   "thorim sif blizzard action", "thorim rim drop action"});

    e.OwnMovement("thorim balcony guard", Role::Any, &Rule<&ThorimBalconyWalk>, TARGET_WALKS | Family::AvoidAoe,
                  {"thorim balcony advance action"});
    e.Multiplier<ThorimVeto>(TARGET_WALKS, "thorim balcony guard", &ThorimBalconyGuarded);
    e.Block("thorim balcony wait", Role::Any, &Rule<&ThorimBalconyHeld>,
            PICKERS | Family::AttackRti | Family::PetAttack | Family::Melee | Family::Charge | Family::Taunt |
                Family::Reach | Family::ReachHeal,
            {"starfall", "bladestorm", "immolation aura", "killing spree", "explosive trap", "immolation trap",
             "fire nova"});
    e.Multiplier<ThorimVeto>(Family::Spell, "thorim balcony wait cast hold", &ThorimBalconyCastHeld);
    e.Block("thorim gauntlet sprint hold", Role::Any, &Rule<&ThorimGauntletSquadOnClock>, 0, {"sprint", "dash"});
    e.Block("thorim balcony cat form hold", Role::Dps, &Rule<&ThorimBalconyCatRun>, 0, {"caster form"});
    e.Block("thorim balcony rebirth hold", Role::Dps, &Rule<&ThorimBalconyWalk>, 0, {"rebirth"});

    e.OwnMovement("thorim lever wait", Role::Any, &Rule<&ThorimLeverWait>, Family::Attack | Family::AvoidAoe,
                  {"thorim gauntlet lever action"});
    e.Block("thorim lever wait", Role::Any, &Rule<&ThorimLeverWait>, Family::Taunt | Family::Charge | PICKERS);

    e.OwnMovement("thorim colossus hold", Role::Any, &Rule<&ColossusHeld>, Family::Attack | Family::AvoidAoe,
                  {"thorim gauntlet lead action", "thorim unreachable step action"});
    e.Block("thorim colossus hold", Role::Any, &Rule<&ColossusHeld>, Family::Charge | PICKERS);

    e.OwnMovement("thorim giant hold", Role::Any, &Rule<&GiantHeld>, Family::Attack | Family::AvoidAoe,
                  {"thorim gauntlet lead action", "thorim unreachable step action"});
    e.Block("thorim giant hold", Role::Any, &Rule<&GiantHeld>, Family::Charge | PICKERS);
    e.Block("thorim giant sight hold", Role::Any, &Rule<&ThorimGiantBehindBlind>, Family::SetBehind);

    e.Block("thorim corridor flee hold", Role::Any, &Rule<&ThorimCorridorFleeHeld>, Family::Flee);
    e.Block("thorim rim flee hold", Role::Any, &Rule<&ThorimFleeClimbsRim>, Family::Flee);
    e.Block("thorim runic smash charge hold", Role::Any, &Rule<&ThorimRunicSmashArmed>,
            Family::Charge | Family::Blink | Family::Disengage,
            {"intercept on enemy healer", "intercept on snare target"});
    e.Block("thorim runic smash behind hold", Role::Any, &Rule<&ThorimRunicSmashArmed>, Family::SetBehind);
    e.Block("thorim runic smash reach hold", Role::NonTank, &Rule<&ThorimRunicSmashReachHeld>, Family::Reach);
    e.Multiplier<ThorimVeto>(Family::Spell, "thorim runic smash cast hold", &ThorimSmashCastHeld);
    e.Block("thorim revive pet hold", Role::Any, &Rule<&ThorimGauntletSquadOnClock>, 0, {"revive pet"});

    e.Block("thorim taunt guard", Role::Any, &Rule<&ThorimTauntWouldSteal>, Family::Taunt);
    e.Block("thorim healer dispel hold", Role::Heal, &Rule<&ThorimPhase2Active>, 0,
            {"cleanse", "cleanse magic on party", "dispel magic", "dispel magic on party"});
    e.Block("thorim phase 2 cc hold", Role::Any, &Rule<&ThorimPhase2Active>, 0,
            {"polymorph", "scare beast on cc", "cyclone on cc", "hibernate on cc", "entangling roots on cc",
             "banish on cc", "fear on cc", "shackle undead", "turn undead", "sap"});
    e.Block("thorim late hold cooldown hold", Role::Tank, &Rule<&ThorimLateHoldsAhead>, 0,
            ThorimLateHoldCooldownNames());
    e.Block("thorim late hold barkskin hold", Role::Tank, &Rule<&ThorimLateHoldsNear>, 0, {"barkskin"});
    e.Block("thorim late hold wrath hold", Role::Tank, &Rule<&ThorimLateHoldWrathHeld>, 0, {"avenging wrath"});
    e.Block("thorim late hold external hold", Role::Heal, &Rule<&ThorimLateHoldsAhead>, 0,
            ThorimLateHoldExternalNames());
    e.Block("thorim hand wrath hold", Role::NonTank, &Rule<&ThorimHandReserved>, 0, {"avenging wrath"});
    e.Multiplier<ThorimVeto>(Family::Spell, "thorim external mana hold", &ThorimExternalManaHeld);
    e.Block("thorim innervate hold", Role::NonTank, &Rule<&ThorimInnervateSaved>, 0, {"innervate"});
    e.Block("thorim lust hold", Role::Any, &Rule<&ThorimLustHeld>, 0, {"bloodlust", "heroism"});

    e.BetweenPulls(&Rule<&NearThorimArena>, [](EncounterBuilder& s)
                   { s.Multiplier<BossNatureAspectHoldMultiplier>(Family::Spell, "thorim"); });
    e.Multiplier<ThorimVeto>(Family::Spell, "thorim chain wait cast hold", &ThorimChainCastHeld);

    e.Block("thorim frost aura hold", Role::Any, &Rule<&IsThorimFrostAuraPaladin>, 0,
            {"devotion aura", "retribution aura", "concentration aura", "crusader aura", "sanctity aura",
             "shadow resistance aura", "fire resistance aura"});

    e.Exclusive("thorim standing walk", Role::Any, &Rule<&KeepsWalk>, Family::Attack);

    e.Tick(&TickThorim);
    e.OnFightEnd(&ResetThorimEncounterState);
}
}

EncounterDefinition const& UldThorimDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_THORIM, BossStateGate, &DefineThorim);
    return definition;
}
