/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "UldDefinitions.h"

#include "BossAuraActions.h"
#include "BossAuraTriggers.h"
#include "BossResistanceMultipliers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "Strategy.h"
#include "ThorimActions.h"
#include "UldEncounterGate.h"
#include "ThorimArena.h"
#include "ThorimBalcony.h"
#include "ThorimColossus.h"
#include "ThorimFrostAura.h"
#include "ThorimGauntlet.h"
#include "ThorimHands.h"
#include "ThorimHealing.h"
#include "ThorimLateHolds.h"
#include "ThorimOpening.h"
#include "ThorimRing.h"
#include "ThorimSquads.h"
#include "ThorimState.h"
#include "ThorimTanks.h"
#include "ThorimTargets.h"
#include "ThorimMultipliers.h"
#include "ThorimTriggers.h"

using namespace UldThorim;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr RaidEncounterRules::FamilyMask PICKERS = Family::DpsAssist | Family::DpsAoe | Family::TankAssist |
                                                   Family::AggressiveTarget | Family::AttackAnything |
                                                   Family::AttackLeastHp;

constexpr RaidEncounterRules::FamilyMask DPS_PICKERS =
    Family::DpsAssist | Family::DpsAoe | Family::AggressiveTarget | Family::AttackAnything | Family::AttackLeastHp;

bool ThorimLeashBreached(PlayerbotAI* botAI) { return ThorimArenaLeashBreached(botAI, botAI->GetBot()); }

bool ThorimArenaSettled(PlayerbotAI* botAI) { return ThorimArenaAnchorSettled(botAI, botAI->GetBot()); }

bool ThorimRingSettled(PlayerbotAI* botAI) { return ThorimMeleeRingSettled(botAI, botAI->GetBot()); }

bool ThorimRingMelee(PlayerbotAI* botAI) { return ThorimRingMeleeOnFloor(botAI, botAI->GetBot()); }

bool ThorimRingStepped(PlayerbotAI* botAI) { return ThorimRingSteppedOut(botAI, botAI->GetBot()); }

bool ThorimRingChainHeld(PlayerbotAI* botAI) { return ThorimRingWaitingOnChain(botAI, botAI->GetBot()); }

bool ThorimSpreeHeld(PlayerbotAI* botAI) { return ThorimKillingSpreeHeld(botAI, botAI->GetBot()); }

bool ThorimPickingFor(PlayerbotAI* botAI)
{
    return botAI->GetState() == BOT_STATE_COMBAT && !PlayerbotAI::IsHeal(botAI->GetBot());
}

bool ThorimTankPicked(PlayerbotAI* botAI) { return ThorimPickingFor(botAI) && ThorimPhase2Active(botAI); }

bool ThorimDpsPicked(PlayerbotAI* botAI)
{
    return ThorimPickingFor(botAI) && (ThorimHasDpsTarget(botAI, botAI->GetBot()) || ThorimSplitActive(botAI));
}

bool ThorimPhase2DpsPicked(PlayerbotAI* botAI) { return ThorimPhase2Active(botAI) && ThorimDpsPicked(botAI); }

bool ThorimTauntWouldSteal(PlayerbotAI* botAI)
{
    if (!ThorimPhase2Active(botAI))
        return false;

    Unit* boss = GetThorim(botAI);
    if (!boss || botAI->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() != boss)
        return false;

    Player* bot = botAI->GetBot();
    Unit* victim = boss->GetVictim();
    if (victim == bot)
        return false;

    Player* holder = victim ? victim->ToPlayer() : nullptr;
    if (holder && PlayerbotAI::IsTank(holder))
        return true;

    return !ThorimAtTankSpots(bot) && !IsThorimAnchorTank(bot);
}

bool ThorimBalconyWalk(PlayerbotAI* botAI)
{
    Player* bot = botAI->GetBot();
    if (!ThorimOnBalconySide(bot) || GetThorimSquad(botAI, bot) != ThorimSquad::Gauntlet)
        return false;

    return IsThorimBalconyAdvanceDue(botAI, bot);
}

bool ThorimFrostAuraHeld(PlayerbotAI* botAI) { return IsThorimFrostAuraPaladin(botAI->GetBot()); }

bool ThorimTankAnchored(PlayerbotAI* botAI) { return ThorimTankOnAnchor(botAI, botAI->GetBot()); }

bool ThorimTankWaiting(PlayerbotAI* botAI) { return ThorimTankBoundForOffTankSpot(botAI, botAI->GetBot()); }

bool ThorimLeverWait(PlayerbotAI* botAI)
{
    ObjectGuid lever;
    return ThorimLeverWaiting(botAI, botAI->GetBot(), lever);
}

bool ThorimGiantHeld(PlayerbotAI* botAI) { return ThorimGauntletGiantHeld(botAI, botAI->GetBot()) != nullptr; }

bool ThorimGiantBehindBlinds(PlayerbotAI* botAI) { return ThorimGiantBehindBlind(botAI, botAI->GetBot()); }

bool ThorimCorridorFlee(PlayerbotAI* botAI) { return ThorimCorridorFleeHeld(botAI, botAI->GetBot()); }

bool ThorimRimFlee(PlayerbotAI* botAI) { return ThorimFleeClimbsRim(botAI, botAI->GetBot()); }

bool ThorimRunicSmashLatched(PlayerbotAI* botAI) { return ThorimRunicSmashArmed(botAI, botAI->GetBot()); }

bool ThorimRunicSmashReach(PlayerbotAI* botAI) { return ThorimRunicSmashReachHeld(botAI, botAI->GetBot()); }

bool ThorimGauntletOnClock(PlayerbotAI* botAI) { return ThorimGauntletSquadOnClock(botAI, botAI->GetBot()); }

bool NearThorimArena(PlayerbotAI* botAI)
{
    return botAI->GetBot()->GetExactDist(ULDUAR_THORIM_NEAR_ARENA_CENTER) <= ULDUAR_THORIM_ENCOUNTER_PROXIMITY;
}

bool ThorimFollowMasterHeld(PlayerbotAI* botAI) { return ThorimFollowMasterStripped(botAI->GetBot()); }

void DefineThorim(EncounterBuilder& e)
{
    e.BetweenPulls(&NearThorimArena,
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
    e.Node<ThorimUnbalancingStrikeSwapTrigger, ThorimUnbalancingStrikeSwapAction>(ACTION_RAID + 2);
    e.Node<ThorimTankPickupTrigger, ThorimTankPickupAction>(ACTION_RAID + 2);
    e.Node<ThorimWaitingTankSwingTrigger, ThorimWaitingTankStopSwingAction>(ACTION_RAID + 1);
    e.Node<ThorimDpsPriorityTrigger, ThorimDpsPriorityAction>(ACTION_RAID);
    e.Node<ThorimStrikeHealTrigger, ThorimStrikeHealAction>(ACTION_CRITICAL_HEAL + 12);
    e.Node<ThorimSlowDispelTrigger, ThorimSlowDispelAction>(ACTION_CRITICAL_HEAL + 11);
    e.Node<ThorimInnervateTrigger, ThorimInnervateAction>(ACTION_HIGH + 9);

    e.Node<ThorimFrostAuraTrigger, ThorimFrostAuraAction>(ACTION_RAID);

    e.Node<ThorimPetLeashTrigger, ThorimPetLeashAction>(ACTION_RAID);

    e.Node<ThorimGauntletPositioningTrigger, ThorimGauntletPositioningAction>(ACTION_RAID);
    e.Node<ThorimGauntletLeverTrigger, ThorimGauntletLeverAction>(ACTION_RAID + 1);
    e.Node<ThorimGauntletLeadTrigger, ThorimGauntletLeadAction>(ACTION_RAID + 1);
    e.Node<ThorimGiantSightTrigger, ThorimGiantSightStepAction>(ACTION_RAID + 1);
    e.Node<ThorimPackSeekTrigger, ThorimPackSeekAction>(ACTION_RAID + 1);

    e.Node<ThorimBalconyAdvanceTrigger, ThorimBalconyAdvanceAction>(ACTION_RAID + 2);

    e.Node<ThorimArenaPositioningTrigger, ThorimArenaPositioningAction>(ACTION_RAID);
    e.BetweenPulls(&NearThorimArena, [](EncounterBuilder& s)
                   { s.Node<ThorimFallFromFloorTrigger, ThorimFallFromFloorAction>(ACTION_RAID + 1); });
    e.Node<ThorimPhase2PositioningTrigger, ThorimPhase2PositioningAction>(ACTION_RAID);
    e.Node<ThorimSifBlizzardTrigger, ThorimSifBlizzardAction>(ACTION_RAID + 3);
    e.Node<ThorimUnreachableTrigger, ThorimUnreachableStepAction>(ACTION_RAID + 3);

    e.Node<ThorimChargedOrbTrigger, ThorimChargedOrbAction>(ACTION_RAID + 4);

    e.Node<ThorimPersonalDefensiveTrigger, ThorimCastPersonalDefensiveAction>(ACTION_RAID + 4);
    e.Node<ThorimLateHoldCooldownTrigger, ThorimLateHoldCooldownAction>(ACTION_RAID + 4);
    e.Node<ThorimLateHoldExternalTrigger, ThorimLateHoldExternalAction>(ACTION_RAID + 4);
    e.Node<ThorimHandTrigger, ThorimHandAction>(ACTION_EMERGENCY + 4);

    e.Node<ThorimRunicSmashTrigger, ThorimRunicSmashAction>(ACTION_RAID + 3);
    e.Node<ThorimRunicBarrierBailTrigger, ThorimRunicBarrierBailAction>(ACTION_RAID + 2);

    e.Node<ThorimArenaLeashTrigger, ThorimArenaLeashAction>(ACTION_RAID + 5);
    e.Node<ThorimRimDropTrigger, ThorimRimDropAction>(ACTION_RAID + 6);

    e.BetweenPulls(&ThorimFollowMasterHeld, [](EncounterBuilder& s)
                   { s.Node<ThorimResetEncounterStateTrigger, ThorimResetEncounterStateAction>(ACTION_RAID); });

    e.Multiplier<ThorimRunicBarrierMultiplier>(Family::Melee | Family::Reach | Family::ReachHeal);

    e.OwnTargeting("thorim disable automatic targeting", Role::Tank, ThorimTankPicked,
                   DPS_PICKERS | Family::TankAssist);
    e.OwnTargeting("thorim disable automatic targeting", Role::NonTank, ThorimDpsPicked, DPS_PICKERS);
    e.OwnTargeting("thorim disable automatic targeting", Role::NonTank, ThorimPhase2DpsPicked, Family::TankAssist);

    e.OwnMovement("thorim movement guard", Role::Any, ThorimRingSettled,
                  Family::Attack | Family::Reach | Family::ReachHeal,
                  {ThorimPhase2PositioningAction::Name, ThorimBalconyAdvanceAction::Name,
                   ThorimSifBlizzardAction::Name, ThorimUnreachableStepAction::Name});
    e.Block("thorim ring aoe hold", Role::Any, ThorimRingMelee, Family::AvoidAoe);
    e.Block("thorim ring blizzard step", Role::Any, ThorimRingStepped, Family::Reach | Family::Charge);
    e.Block("thorim ring chain wait", Role::Any, ThorimRingChainHeld, Family::Reach | Family::Charge);
    e.Block("thorim killing spree hold", Role::Any, ThorimSpreeHeld, 0, {"killing spree"});

    e.OwnMovement("thorim tank anchor guard", Role::Tank, ThorimTankAnchored,
                  Family::Attack | Family::Reach | Family::ReachHeal,
                  {ThorimPhase2PositioningAction::Name, ThorimBalconyAdvanceAction::Name,
                   ThorimUnreachableStepAction::Name});
    e.Block("thorim waiting tank charge hold", Role::Tank, ThorimTankWaiting, Family::Charge);
    e.Multiplier<ThorimWaitingTankHoldMultiplier>(Family::Melee | Family::Spell);

    e.Exclusive("thorim arena leash", Role::Any, ThorimLeashBreached, Family::AvoidAoe | PICKERS,
                {ThorimArenaLeashAction::Name, ThorimArenaPositioningAction::Name, ThorimChargedOrbAction::Name,
                 ThorimSifBlizzardAction::Name, ThorimDpsPriorityAction::Name, ThorimRimDropAction::Name});

    e.Multiplier<ThorimArenaTargetGuardMultiplier>(Family::Attack | Family::Reach | Family::ReachHeal);

    e.OwnMovement("thorim arena anchor guard", Role::Any, ThorimArenaSettled,
                  Family::Attack | Family::Reach | Family::ReachHeal | Family::AvoidAoe,
                  {ThorimArenaPositioningAction::Name, ThorimArenaLeashAction::Name, ThorimChargedOrbAction::Name,
                   ThorimSifBlizzardAction::Name, ThorimRimDropAction::Name});

    e.OwnMovement("thorim balcony guard", Role::Any, ThorimBalconyWalk,
                  Family::Attack | Family::Reach | Family::ReachHeal | Family::AvoidAoe,
                  {ThorimBalconyAdvanceAction::Name});
    e.Multiplier<ThorimBalconyGuardMultiplier>(Family::Attack | Family::Reach | Family::ReachHeal);

    e.OwnMovement("thorim lever wait", Role::Any, ThorimLeverWait, Family::Attack | Family::AvoidAoe,
                  {ThorimGauntletLeverAction::Name});
    e.Block("thorim lever wait", Role::Any, ThorimLeverWait,
            Family::TankAssist | Family::Taunt | Family::Charge | DPS_PICKERS);

    e.OwnMovement("thorim giant hold", Role::Any, ThorimGiantHeld, Family::Attack | Family::AvoidAoe,
                  {ThorimGauntletLeadAction::Name, ThorimUnreachableStepAction::Name});
    e.Block("thorim giant hold", Role::Any, ThorimGiantHeld, Family::TankAssist | Family::Charge | DPS_PICKERS);
    e.Block("thorim giant sight hold", Role::Any, ThorimGiantBehindBlinds, Family::SetBehind);

    e.Block("thorim corridor flee hold", Role::Any, ThorimCorridorFlee, Family::Flee);
    e.Block("thorim rim flee hold", Role::Any, ThorimRimFlee, Family::Flee);
    e.Block("thorim runic smash charge hold", Role::Any, ThorimRunicSmashLatched,
            Family::Charge | Family::Blink | Family::Disengage,
            {"intercept on enemy healer", "intercept on snare target"});
    e.Block("thorim runic smash behind hold", Role::Any, ThorimRunicSmashLatched, Family::SetBehind);
    e.Block("thorim runic smash reach hold", Role::NonTank, ThorimRunicSmashReach, Family::Reach);
    e.Multiplier<ThorimRunicSmashCastHoldMultiplier>(Family::Spell);
    e.Block("thorim revive pet hold", Role::Any, ThorimGauntletOnClock, 0, {"revive pet"});

    e.Block("thorim taunt guard", Role::Any, ThorimTauntWouldSteal, Family::Taunt);
    e.Block("thorim healer dispel hold", Role::Heal, ThorimPhase2Active, 0,
            {"cleanse", "cleanse magic on party", "dispel magic", "dispel magic on party"});
    e.Block("thorim phase 2 cc hold", Role::Any, ThorimPhase2Active, 0,
            {"polymorph", "scare beast on cc", "cyclone on cc", "hibernate on cc", "entangling roots on cc",
             "banish on cc", "fear on cc", "shackle undead", "turn undead", "sap"});
    e.Block("thorim late hold cooldown hold", Role::Tank, ThorimLateHoldsAhead, 0, ThorimLateHoldCooldownNames());
    e.Block("thorim late hold barkskin hold", Role::Tank, ThorimLateHoldsNear, 0, {"barkskin"});
    e.Block("thorim late hold wrath hold", Role::Tank, ThorimLateHoldWrathHeld, 0, {"avenging wrath"});
    e.Block("thorim late hold external hold", Role::Heal, ThorimLateHoldsAhead, 0, ThorimLateHoldExternalNames());
    e.Block("thorim hand wrath hold", Role::NonTank, ThorimHandReserved, 0, {"avenging wrath"});
    e.Multiplier<ThorimExternalManaHoldMultiplier>(Family::Spell);
    e.Block("thorim innervate hold", Role::NonTank, ThorimInnervateSaved, 0, {"innervate"});
    e.Block("thorim lust hold", Role::Any, ThorimLustHeld, 0, {"bloodlust", "heroism"});

    e.BetweenPulls(&NearThorimArena, [](EncounterBuilder& s)
                   { s.Multiplier<BossNatureAspectHoldMultiplier>(Family::Spell, "thorim"); });
    e.Multiplier<ThorimChainWaitCastHoldMultiplier>(Family::Spell);

    e.Block("thorim frost aura hold", Role::Any, ThorimFrostAuraHeld, 0,
            {"devotion aura", "retribution aura", "concentration aura", "crusader aura", "sanctity aura",
             "shadow resistance aura", "fire resistance aura"});

    e.Tick(TickThorim);
    e.OnFightEnd(ResetThorimEncounterState);
}
}

EncounterDefinition const& UldThorimDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_THORIM, BossStateGate, &DefineThorim);
    return definition;
}
