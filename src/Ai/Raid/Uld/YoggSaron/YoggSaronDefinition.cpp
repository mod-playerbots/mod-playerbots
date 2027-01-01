/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BossAuraActions.h"
#include "BossAuraTriggers.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "RaidAntiFear.h"
#include "RaidTankDefensive.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"
#include "YoggSaronAreaTaunt.h"
#include "YoggSaronArmy.h"
#include "YoggSaronBeacon.h"
#include "YoggSaronBrain.h"
#include "YoggSaronBrainLink.h"
#include "YoggSaronCommon.h"
#include "YoggSaronDrag.h"
#include "YoggSaronGaze.h"
#include "YoggSaronIllusions.h"
#include "YoggSaronInterrupts.h"
#include "YoggSaronNova.h"
#include "YoggSaronPets.h"
#include "YoggSaronPhase3.h"
#include "YoggSaronPortals.h"
#include "YoggSaronPredict.h"
#include "YoggSaronRoar.h"
#include "YoggSaronSara.h"
#include "YoggSaronShare.h"
#include "YoggSaronSkulls.h"
#include "YoggSaronSpacing.h"
#include "YoggSaronState.h"
#include "YoggSaronTankSaves.h"
#include "YoggSaronTanks.h"
#include "YoggSaronTargets.h"
#include "YoggSaronTentacles.h"
#include "YoggSaronVetoes.h"

using namespace UldYoggSaron;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool YoggSaronGuardianToHold(Player* bot)
{
    constexpr float guardianSearchRadius = 70.0f;
    return YoggSaronInPhase3(bot) && YoggSaronHoldableGuardianWithin(bot, guardianSearchRadius);
}

bool YoggSaronTankTargetOwned(Player* bot)
{
    return YoggSaronInPhase2(bot) || YoggSaronAreaTauntRunning(bot) || YoggSaronGuardianToHold(bot);
}

bool YoggSaronBrainIsTarget(Player* bot)
{
    if (!YoggSaronOnBrainLevel(bot))
        return false;

    Unit* target = CurrentTargetOf(bot);
    return target && target->GetEntry() == NPC_BRAIN;
}

bool YoggSaronCrusherIsTarget(Player* bot)
{
    Unit* target = CurrentTargetOf(bot);
    return target && target->IsAlive() && target->GetEntry() == NPC_CRUSHER_TENTACLE &&
           !YoggSaronCrusherStunHolds(bot, target);
}

bool YoggSaronInsideRing(Player* bot)
{
    return EdgeFromMiddle(bot) < ULDUAR_YOGG_SARON_BODY_KNOCKBACK_CLEAR_RADIUS && YoggSaronEncounterActive(bot);
}

class YoggSaronBrainLustTrigger : public Trigger
{
public:
    static constexpr char const* Name = "yogg-saron brain lust trigger";

    explicit YoggSaronBrainLustTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override { return BrainLustDue(bot); }
};

class YoggSaronAntiFearTrigger : public RaidAntiFearTrigger
{
public:
    static constexpr char const* Name = "yogg-saron anti fear trigger";

    explicit YoggSaronAntiFearTrigger(PlayerbotAI* botAI) : RaidAntiFearTrigger(botAI, Name) {}

protected:
    bool FearWindowActive() override { return YoggSaronPastPhase1(bot); }
};

class YoggSaronAntiFearAction : public RaidAntiFearAction
{
public:
    static constexpr char const* Name = "yogg-saron anti fear action";

    explicit YoggSaronAntiFearAction(PlayerbotAI* botAI) : RaidAntiFearAction(botAI, Name) {}

protected:
    bool FearWindowActive() override { return YoggSaronPastPhase1(bot); }
};

class YoggSaronAntiFearTotemGuardMultiplier : public RaidAntiFearTotemGuardMultiplier
{
public:
    explicit YoggSaronAntiFearTotemGuardMultiplier(PlayerbotAI* botAI)
        : RaidAntiFearTotemGuardMultiplier(botAI, "yogg-saron anti fear totem guard multiplier")
    {
    }

protected:
    bool FearWindowActive() override { return YoggSaronPastPhase1(bot); }
};

class YoggSaronPetAutocastTrigger : public Trigger
{
public:
    static constexpr char const* Name = "yogg-saron pet autocast trigger";

    explicit YoggSaronPetAutocastTrigger(PlayerbotAI* botAI) : Trigger(botAI, Name) {}
    bool IsActive() override { return PetAutocastOff(bot); }
};

void DefineYoggSaron(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);

    e.Node(
        "sara shadow resistance trigger",
        [](PlayerbotAI* botAI) -> Trigger* { return new BossShadowResistanceTrigger(botAI, "sara"); },
        "sara shadow resistance action",
        [](PlayerbotAI* botAI) -> Action* { return new BossShadowResistanceAction(botAI, "sara"); }, ACTION_RAID);
    e.Node(
        "yogg-saron shadow resistance trigger",
        [](PlayerbotAI* botAI) -> Trigger* { return new BossShadowResistanceTrigger(botAI, "yogg-saron"); },
        "yogg-saron shadow resistance action",
        [](PlayerbotAI* botAI) -> Action* { return new BossShadowResistanceAction(botAI, "yogg-saron"); }, ACTION_RAID);
    rows.Node("yogg-saron shadow aura trigger", When(&ShadowAuraDue), "yogg-saron shadow aura action",
              Cast("shadow resistance aura", &Self), ACTION_RAID);
    rows.Node("yogg-saron guardian positioning trigger", When(&OffTheStack), "yogg-saron guardian positioning action",
              Walker(&WalkToTheStack), ACTION_RAID);
    rows.Node("yogg-saron phase 1 spacing trigger", When(&Phase1HazardNear), "yogg-saron phase 1 spacing action",
              Walker(&DodgePhase1Hazards), ACTION_RAID + 2);
    rows.Node("yogg-saron phase 1 station trigger", When(&OffPhase1Station), "yogg-saron phase 1 station action",
              Walker(&WalkToPhase1Station), ACTION_RAID);
    rows.Node("yogg-saron dark volley trigger", When(&KickDue), "yogg-saron dark volley interrupt action", Do(&Kick),
              ACTION_EMERGENCY + 1);
    rows.Node("yogg-saron sanity trigger", When(&SanityDue), "yogg-saron sanity action", Walker(&WalkToSanityWell),
              ACTION_RAID + 1);
    e.Node<YoggSaronAntiFearTrigger, YoggSaronAntiFearAction>(ACTION_RAID + 2);
    rows.Node("yogg-saron phase 3 control trigger", When(&TankStrategiesOff), "yogg-saron phase 3 control action",
              Do(&SetTankStrategies), ACTION_RAID);
    rows.Node("yogg-saron set dps priority trigger", When(&TargetPriorityDue), "yogg-saron set dps priority action",
              Fighter(&SetTargetPriority), ACTION_RAID + 1);
    rows.Node("yogg-saron phase 2 spacing trigger", When(&Phase2HazardNear), "yogg-saron phase 2 spacing action",
              Walker(&DodgePhase2Hazards), ACTION_RAID + 3);
    rows.Node("yogg-saron brain link trigger", When(&BrainLinkTooFar), "yogg-saron brain link action",
              Walker(&CloseBrainLink), ACTION_RAID + 1.5f);
    rows.Node("yogg-saron move to enter portal trigger", When(&PortalWalkDue),
              "yogg-saron move to enter portal action", Walker(&WalkToPortal), ACTION_RAID);
    rows.Node("yogg-saron use portal trigger", When(&PortalClickDue), "yogg-saron use portal action",
              Do(&ClickPortal), ACTION_RAID + 3.5f);
    rows.Node("yogg-saron fall from floor trigger", When(&FellFromFloor), "yogg-saron fall from floor action",
              Walker(&BackOntoFloor), ACTION_RAID);
    rows.Node("yogg-saron stop following trigger", When(&FollowsInPhase2), "yogg-saron stop following action",
              Do(&StopFollowing), ACTION_RAID);
    rows.Node("yogg-saron illusion room trigger", When(&IllusionRoomDue), "yogg-saron illusion room action",
              Walker(&WorkIllusionRoom), ACTION_RAID);
    rows.Node("yogg-saron move to exit portal trigger", When(&ExitDue), "yogg-saron move to exit portal action",
              Walker(&TakeExitPortal), ACTION_RAID + 4);
    rows.Node("yogg-saron lunatic gaze trigger", When(&GazeDue), "yogg-saron lunatic gaze action",
              Fighter(&TurnFromGaze), ACTION_EMERGENCY);
    rows.Node("yogg-saron laughing skull trigger", When(&SkullsInView), "yogg-saron laughing skull action",
              Walker(&TurnFromSkulls), ACTION_EMERGENCY);
    rows.Node("yogg-saron phase 3 positioning trigger", When(&Phase3StationDue),
              "yogg-saron phase 3 positioning action", Walker(&WalkToPhase3Station), ACTION_RAID);
    rows.Node("yogg-saron guardian control trigger", When(&GuardianControlDue), "yogg-saron guardian control action",
              Fighter(&ControlGuardians), ACTION_RAID + 3);
    rows.Node("yogg-saron vigilance trigger", When(&VigilanceDue), "yogg-saron vigilance action", Do(&CastVigilance),
              ACTION_RAID + 2.5f);
    rows.Node("yogg-saron tank pile facing trigger", When(&PileTurnDue), "yogg-saron tank pile facing action",
              Do(&FacePile), ACTION_RAID + 2.75f);
    rows.Node("yogg-saron beacon drag trigger", When(&BeaconDragDue), "yogg-saron beacon drag action",
              Fighter(&DragMark), ACTION_RAID + 4);
    rows.Node("yogg-saron beacon stage trigger", When(&BeaconStageDue), "yogg-saron beacon stage action",
              Walker(&WalkToBeaconStage), ACTION_RAID + 3.5f);
    rows.Node("yogg-saron beacon bear form trigger", When(&BearFormDue), "yogg-saron beacon bear form action",
              Do(&TakeBearForm), ACTION_RAID + 4.5f);
    rows.Node("yogg-saron phase 3 lust trigger", When(&Phase3LustDue), "yogg-saron phase 3 lust action",
              Do(&CastLust), ACTION_RAID + 2);
    e.Node<YoggSaronBrainLustTrigger>("yogg-saron phase 3 lust action", ACTION_RAID + 2);
    rows.Node("yogg-saron phase 3 yogg dot trigger", When(&YoggDotDue), "yogg-saron phase 3 yogg dot action",
              Do(&CastYoggDot), ACTION_HIGH + 4.1f);
    rows.Node("yogg-saron area taunt stage trigger", When(&AreaStageDue), "yogg-saron area taunt stage action",
              Walker(&WalkToAreaStage), ACTION_RAID + 0.5f);
    rows.Node("yogg-saron area cover trigger", When(&AreaCoverDue), "yogg-saron area cover action",
              Do(&CastAreaCover), ACTION_EMERGENCY + 5.75f);
    rows.Node("yogg-saron area shout trigger", When(&AreaShoutDue), "yogg-saron area shout action",
              Do(&CastAreaShout), ACTION_EMERGENCY + 5.75f);
    rows.Node("yogg-saron army trigger", When(&ArmyDue), "yogg-saron army action", Do(&RaiseArmy),
              ACTION_EMERGENCY + 5.5f);
    rows.Node("yogg-saron squeeze escape trigger", When(&SqueezeEscapeDue), "yogg-saron squeeze escape action",
              Do(&EscapeSqueeze), ACTION_RAID + 1);
    rows.Node("yogg-saron squeeze rescue trigger", When(&SqueezeRescueDue), "yogg-saron squeeze rescue action",
              Do(&RescueSqueezed), ACTION_RAID + 6);

    rows.Node("yogg-saron nova raid cooldown trigger", When(&NovaRaidCoverDue), "yogg-saron nova raid cooldown action",
              Do(&CastNovaRaidCover), ACTION_EMERGENCY + 7);
    rows.Node("yogg-saron nova defensive trigger", When(&NovaButtonDue), "yogg-saron nova defensive action",
              Do(&PressNovaButton), ACTION_EMERGENCY + 6);
    rows.Node("yogg-saron nova external trigger", When(&NovaExternalDue), "yogg-saron nova external action",
              Do(&CastNovaExternal), ACTION_EMERGENCY + 5);

    rows.Node("yogg-saron beacon defensive trigger", When(&BeaconButtonDue), "yogg-saron beacon defensive action",
              Do(&PressBeaconButton), ACTION_EMERGENCY + 6);
    rows.Node("yogg-saron beacon external trigger", When(&BeaconExternalDue), "yogg-saron beacon external action",
              Do(&CastBeaconExternal), ACTION_EMERGENCY + 5);

    rows.Node("yogg-saron tank save trigger", When(&TankSaveDue), "yogg-saron tank save action", Do(&PressTankSave),
              ACTION_EMERGENCY + 5.5f);
    rows.Node("yogg-saron raid save trigger", When(&RaidSaveDue), "yogg-saron raid save action", Do(&CastRaidSave),
              ACTION_EMERGENCY + 5.25f);
    rows.Node("yogg-saron tank lay on hands trigger", When(&TankLayOnHandsDue),
              "yogg-saron tank lay on hands action", Do(&CastTankLayOnHands), ACTION_EMERGENCY + 4);

    rows.Node("yogg-saron roar aura mastery trigger", When(&RoarMasteryDue), "yogg-saron roar aura mastery action",
              Do(&PressRoarMastery), ACTION_EMERGENCY + 8);

    rows.Node("yogg-saron healer combat engine trigger", When(&HealerEngineDue),
              "yogg-saron healer combat engine action", Do(&EnterCombatEngine), ACTION_EMERGENCY + 9);
    rows.Node("yogg-saron spike heal trigger", When(&SpikeHealDue), "yogg-saron spike heal action",
              Do(&CastSpikeHeal), ACTION_CRITICAL_HEAL + 14);
    rows.Node("yogg-saron heal ahead trigger", When(&HealAheadDue), "yogg-saron heal ahead action",
              Do(&CastHealAhead), ACTION_CRITICAL_HEAL + 13);
    rows.Node("yogg-saron roar aura trigger", When(&RoarAuraDue), "yogg-saron roar aura action", Do(&CastRoarAura),
              ACTION_RAID + 1);
    rows.Node("yogg-saron illusion facing trigger", When(&SkullsBehindTarget), "yogg-saron illusion facing action",
              Walker(&StepClearOfSkulls), ACTION_RAID + 3);
    rows.Node("yogg-saron pet guard trigger", When(&PetGuardDue), "yogg-saron pet guard action", Do(&GuardPets),
              ACTION_RAID + 2);
    rows.Node("yogg-saron diminish power break trigger", When(&PowerBreakDue),
              "yogg-saron diminish power break action", Fighter(&BreakPower), ACTION_RAID + 1.75f);
    rows.Node("yogg-saron body detour trigger", When(&BodyInTheWay), "yogg-saron body detour action",
              Walker(&WalkRoundBody), ACTION_RAID - 1);
    rows.Node("yogg-saron diminish power judgement trigger", When(&JudgementDue),
              "yogg-saron diminish power judgement action", Do(&JudgeCrusher), ACTION_RAID - 0.5f);
    rows.Node("yogg-saron mortal strike trigger", When(&MortalStrikeDue), "yogg-saron mortal strike action",
              Do(&StrikeMortally), ACTION_RAID - 0.5f);
    rows.Node("yogg-saron warlock pet trigger", When(&PetSummonDue), "yogg-saron warlock pet action", Do(&SummonPet),
              ACTION_RAID - 0.5f);
    e.Node<YoggSaronPetAutocastTrigger>("toggle pet spell", ACTION_RAID + 2);
    rows.Node("yogg-saron tank rebirth trigger", When(&TankRebirthDue), "yogg-saron tank rebirth action",
              Do(&CastTankRebirth), ACTION_RAID + 0.5f);
    rows.Node("yogg-saron illusion healer station trigger", When(&HealerStationDue),
              "yogg-saron illusion healer station action", Walker(&WalkToHealerStation), ACTION_RAID);
    rows.Node("yogg-saron reprisal regroup trigger", When(&RegroupDue), "yogg-saron reprisal regroup action",
              Walker(&RegroupOnHealer), ACTION_RAID);
    rows.Node("yogg-saron reprisal heal trigger", When(&ReprisalHealDue), "yogg-saron reprisal heal action",
              Do(&HealHeldRaider), ACTION_RAID - 1);
    rows.Node("yogg-saron brain spot trigger", When(&OffBrainSpot), "yogg-saron brain spot action",
              Walker(&WalkToBrainSpot), ACTION_RAID);
    rows.Node("yogg-saron nitro boosts trigger", When(&NitroToBrainDue), "yogg-saron nitro boosts action",
              Do(&NitroToBrain), ACTION_RAID + 0.5f);
    rows.Node("yogg-saron brain dash trigger", When(&DashToBrainDue), "yogg-saron brain dash action",
              Do(&DashToBrain), ACTION_RAID + 0.5f);
    rows.Node("yogg-saron brain charge trigger", When(&ChargeBrainDue), "yogg-saron brain charge action",
              Do(&ChargeBrain), ACTION_RAID + 0.25f);

    e.OwnTargeting("yogg-saron dps target guard multiplier", Role::NonTank, &Rule<&YoggSaronEncounterActive>,
                   Family::DpsAssist);
    e.OwnTargeting("yogg-saron dps target guard multiplier", Role::Tank, &Rule<&YoggSaronTankTargetOwned>,
                   Family::TankAssist);

    e.Block("yogg-saron displacement guard multiplier", Role::Any, &Rule<&YoggSaronEncounterActive>,
            Family::Blink | Family::Disengage);
    e.Block("yogg-saron displacement guard multiplier", Role::Any, &Rule<&YoggSaronInPhase1>, Family::Charge,
            {"killing spree"});
    e.Block("yogg-saron displacement guard multiplier", Role::Any, &Rule<&YoggSaronBrainIsTarget>, Family::Charge,
            {"killing spree"});
    e.Block("yogg-saron displacement guard multiplier", Role::Any, &Rule<&YoggSaronCrusherIsTarget>, Family::Charge,
            {"killing spree"});

    e.Block("yogg-saron reprisal hold", Role::Any, &Rule<&YoggSaronReprisalHold>,
            Family::Melee | Family::DpsAoe | Family::AggressiveTarget | Family::AttackAnything |
                Family::AttackLeastHp | Family::AttackRti | Family::DebuffOnAttacker | Family::Charge);

    e.Block("yogg-saron illusion stage hold", Role::Any, &Rule<&YoggSaronIllusionStaged>,
            Family::Melee | Family::DpsAoe | Family::AggressiveTarget | Family::AttackAnything |
                Family::AttackLeastHp | Family::DebuffOnAttacker | Family::Charge);

    e.Block("yogg-saron brain hold", Role::Any, &Rule<&YoggSaronBrainHeld>,
            Family::Melee | Family::DpsAoe | Family::AggressiveTarget | Family::AttackAnything |
                Family::AttackLeastHp | Family::AttackRti | Family::Charge | Family::PetAttack);
    e.Block("yogg-saron brain dot hold", Role::Any, &Rule<&YoggSaronBrainDotHeld>, Family::DebuffOnAttacker);

    e.Block("yogg-saron portal spot hold", Role::Any, &Rule<&YoggSaronOwnsPortalWalk>,
            Family::Reach | Family::ReachHeal | Family::SetBehind | Family::RearFlank |
                Family::CombatFormationMove | Family::Charge | Family::Follow | Family::MoveRandom);

    e.Block("yogg-saron crusher pet spell hold", Role::Any, &Rule<&YoggSaronCrusherIsTarget>, 0, {"shadowfiend"});

    e.Multiplier<YoggSaronVeto>(Family::Flee | Family::SetBehind | Family::Reach | Family::ReachHeal,
                                "yogg-saron movement guard multiplier", &MovementHeld);

    e.Multiplier<YoggSaronVeto>(Family::AnyAction, "yogg-saron phase 1 aoe hold multiplier", &Phase1AoeHeld);
    e.Multiplier<YoggSaronVeto>(Family::AnyAction, "yogg-saron illusion multi target hold multiplier",
                                &IllusionAoeHeld);
    e.Multiplier<YoggSaronVeto>(Family::Spell, "yogg-saron exit hold cast multiplier", &ExitCastHeld);
    e.Multiplier<YoggSaronVeto>(Family::Spell, "yogg-saron held target cast multiplier", &HeldTargetCast);
    e.Multiplier<YoggSaronVeto>(Family::AnyAction, "yogg-saron phase 3 area multiplier", &Phase3AreaHeld);
    e.Multiplier<YoggSaronVeto>(Family::Spell, "yogg-saron crusher area hold multiplier", &CrusherAreaHeld);
    e.Multiplier<YoggSaronVeto>(Family::Spell, "yogg-saron save mana hold", &SaveManaHeld);
    e.Multiplier<YoggSaronVeto>(Family::Spell, "yogg-saron raid save hold", &RaidSaveHeld);
    e.Multiplier<YoggSaronVeto>(Family::Spell, "yogg-saron totem bar mana", &TotemBarHeld);
    e.Multiplier<YoggSaronVeto>(Family::Spell, "yogg-saron army rune hold", &ArmyRunesHeld);
    e.Block("yogg-saron exit poison hold", Role::NonTank, &Rule<&YoggSaronExitPoisonHeld>, 0,
            {"best main hand poison", "best off hand poison"});

    e.Block("yogg-saron stack food guard multiplier", Role::Any, &Rule<&YoggSaronInsideRing>, 0, {"eat", "drink"});

    e.Block("yogg-saron nova defensive hold", Role::Melee, &Rule<&YoggSaronNovaHold>, 0, HeldMagicDefensiveNames());

    e.Block("yogg-saron nova cooldown hold", Role::Any, &Rule<&YoggSaronNovaHold>, 0,
            {"pain suppression", "pain suppression on party", "guardian spirit on party",
             "divine sacrifice"});

    e.Block("yogg-saron shadow aura hold", Role::Any, &Rule<&YoggSaronShadowAuraHeld>, 0,
            {"devotion aura", "retribution aura", "concentration aura", "crusader aura", "sanctity aura",
             "shadow resistance aura", "fire resistance aura", "frost resistance aura"});

    e.Block("yogg-saron shadow aura other hold", Role::Any, &Rule<&YoggSaronShadowAuraOtherHeld>, 0,
            {"shadow resistance aura", "sara shadow resistance action", "yogg-saron shadow resistance action"});

    e.Block("yogg-saron battle rez hold", Role::Any, &Rule<&YoggSaronBattleRezHeld>, 0, {"rebirth"});

    e.Block("yogg-saron roar aura hold", Role::Any, &Rule<&YoggSaronRoarAuraHeld>, 0,
            {"devotion aura", "retribution aura", "crusader aura", "sanctity aura", "shadow resistance aura",
             "fire resistance aura", "frost resistance aura", "sara shadow resistance action",
             "yogg-saron shadow resistance action"});

    e.Block("yogg-saron beacon immunity hold", Role::Any, &Rule<&YoggSaronBeaconImmunityHeld>, 0,
            {"divine shield", "ice block"});

    e.Block("yogg-saron beacon hunter hold", Role::Any, &Rule<&YoggSaronBeaconHunterHold>, 0,
            {"feign death", "deterrence"});

    e.Block("yogg-saron beacon bear hold", Role::Any, &Rule<&YoggSaronBeaconBearHeld>, 0,
            {"cat form", "caster form", "rebirth"});

    e.Block("yogg-saron tank form hold", Role::Tank, &Rule<&YoggSaronEncounterActive>, 0, {"caster form"});

    e.Block("yogg-saron death ray avoid aoe hold", Role::Any, &Rule<&YoggSaronDeathRayNear>, Family::AvoidAoe);

    e.Block("yogg-saron tank swap hold", Role::Tank, &Rule<&YoggSaronTankShedding>, 0,
            {"consecration", "hammer of the righteous", "avenger's shield", "hand of reckoning",
             "righteous defense"});

    e.Block("yogg-saron phase 3 taunt hold", Role::Tank, &Rule<&YoggSaronInPhase3>, Family::Taunt);

    e.Block("yogg-saron area taunt hold", Role::Tank, &Rule<&YoggSaronAreaTauntRunning>, 0,
            {"consecration", "hammer of the righteous", "avenger's shield", "holy wrath", "thunder clap", "shockwave",
             "cleave", "challenging shout", "swipe (bear)", "maul", "challenging roar", "death and decay",
             "blood boil", "heart strike", "howling blast", "pestilence"});
    e.Block("yogg-saron area taunt form hold", Role::NonTank, &Rule<&YoggSaronAreaTauntFormHeld>, 0,
            {"cat form", "caster form", "moonkin form"});
    e.Block("yogg-saron phase 3 control hold", Role::Ranged, &Rule<&YoggSaronBesideDealer>, 0,
            {"frost nova", "psychic scream", "war stomp"});

    e.Block("yogg-saron army hold", Role::Any, &Rule<&YoggSaronEncounterActive>, 0, {"army of the dead"});
    e.Block("yogg-saron army rune weapon hold", Role::NonTank, &Rule<&YoggSaronArmyAhead>, 0, {"empower rune weapon"});

    e.Block("yogg-saron tank wrath hold", Role::Tank, &Rule<&YoggSaronTankWrathHeld>, 0, {"avenging wrath"});
    e.Block("yogg-saron dragger wrath hold", Role::NonTank, &Rule<&YoggSaronDraggerWrathHeld>, 0, {"avenging wrath"});

    e.Block("yogg-saron tank button hold", Role::Tank, &Rule<&YoggSaronTankButtonsHeld>, 0, YoggSaronTankButtonNames());
    e.Block("yogg-saron hand of protection reserve", Role::Any, &Rule<&YoggSaronEncounterActive>, 0,
            {"hand of protection on party"});

    e.Block("yogg-saron lay on hands hold", Role::Any, &Rule<&YoggSaronEncounterActive>, 0, {"lay on hands on party"});
    e.Block("yogg-saron lay on hands hold", Role::NonTank, &Rule<&YoggSaronEncounterActive>, 0, {"lay on hands"});
    e.Block("yogg-saron lay on hands hold", Role::Tank, &Rule<&YoggSaronBeforePhase3>, 0, {"lay on hands"});

    e.Block("yogg-saron healer target hold", Role::Heal, &Rule<&YoggSaronHealerTargetless>, 0, {"drop target"});

    e.Multiplier<YoggSaronVeto>(Family::AnyMovement, "yogg-saron phase 1 walk guard multiplier", &Phase1WalkHeld);
    e.Block("yogg-saron melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});
    e.Block("yogg-saron sanity hold", Role::Any, &Rule<&SanityDue>,
            Family::Reach | Family::SetBehind | Family::RearFlank | Family::CombatFormationMove | Family::Charge |
                Family::Follow,
            {"yogg-saron body detour action"});
    e.Block("yogg-saron tank spot hold", Role::Tank, &Rule<&YoggSaronTankHoldsSpot>, Family::TankFace);
    e.Block("yogg-saron area taunt spot hold", Role::Any, &Rule<&YoggSaronAreaTauntElected>,
            Family::SetBehind | Family::RearFlank);
    e.Multiplier<YoggSaronAntiFearTotemGuardMultiplier>(Family::Spell);
    rows.KeepStandingWalk("yogg-saron standing walk");

    e.Tick(YoggSaronTick);
    e.OnFightEnd(YoggSaronForgetPull);
}
}

EncounterDefinition const& UldYoggSaronDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_YOGGSARON, BossStateGate, &DefineYoggSaron);
    return definition;
}
