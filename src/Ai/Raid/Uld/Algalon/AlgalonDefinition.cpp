/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AlgalonBerserk.h"
#include "AlgalonBigBang.h"
#include "AlgalonBuffs.h"
#include "AlgalonDefensives.h"
#include "AlgalonDodge.h"
#include "AlgalonExplosions.h"
#include "AlgalonHealing.h"
#include "AlgalonHide.h"
#include "AlgalonKiting.h"
#include "AlgalonPositions.h"
#include "AlgalonPredict.h"
#include "AlgalonStars.h"
#include "AlgalonTanks.h"
#include "AlgalonVetoes.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"

using namespace UldAlgalon;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool CooldownsHeld(Player* bot)
{
    return AlgalonEngaged(bot) &&
           (AlgalonBigBangCasting(bot) || AlgalonBigBangWithin(bot, ULDUAR_ALGALON_COOLDOWN_HOLD_SECONDS) ||
            IsAlgalonPhased(bot));
}

bool PhaseStripGuarded(Player* bot) { return CooldownsHeld(bot) || AlgalonPhaseStripPending(bot); }

bool ExplosionButtonsHeld(Player* bot)
{
    return AlgalonEngaged(bot) && bot->GetHealthPct() > ULDUAR_ALGALON_BUTTON_HOLD_PCT &&
           (IsAlgalonPhased(bot) || (AlgalonInPhaseOne(bot) && !IsAlgalonSwapTank(bot)));
}

bool DeterrenceHeld(Player* bot)
{
    return AlgalonInPhaseOne(bot) && !IsAlgalonPhased(bot) && GetAlgalonBossTank(bot) != bot;
}

bool StarTeamFocused(Player* bot)
{
    return IsAlgalonStarTeam(bot) && GetAlgalonStarTarget(bot) && AlgalonEngaged(bot);
}

bool SmashHold(Player* bot) { return AlgalonEngaged(bot) && AlgalonSmashHoldsGround(bot); }

bool SmashChargeHold(Player* bot)
{
    if (SmashHold(bot))
        return true;

    Unit* target = CurrentTargetOf(bot);
    return AlgalonEngaged(bot) && target &&
           AlgalonCosmicSmashMarkerNear(bot, target->GetPosition(),
                                        ULDUAR_ALGALON_COSMIC_SMASH_CLEARANCE + target->GetCombatReach());
}

struct AlgalonAbsence
{
    uint32 instanceId = 0;
    uint32 tick = 0;
};

bool AlgalonGateLive(PlayerbotAI* botAI, uint32 encounterId)
{
    thread_local AlgalonAbsence absent;
    Player* bot = botAI ? botAI->GetBot() : nullptr;
    if (!bot || (absent.tick == WorldTick() && absent.instanceId == bot->GetInstanceId()))
        return false;

    InstanceScript* instance = bot->GetInstanceScript();
    if (!instance || encounterId >= instance->GetEncounterCount())
        return false;

    EncounterState const state = instance->GetBossState(encounterId);
    if (state == IN_PROGRESS || state == DONE)
        return state == IN_PROGRESS;

    Creature* boss = FindAlgalon(bot);
    if (!boss)
        absent = {bot->GetInstanceId(), WorldTick()};

    return boss && boss->IsInCombat();
}

constexpr EncounterGate AlgalonGate{&AlgalonGateLive, &AlgalonGateLive, &BossStateGateBetweenPulls};

void DefineAlgalon(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("algalon berserk hold", When(&IsAlgalonBerserkHoldDue), "algalon berserk hold action",
              Do(&HoldThroughBerserk), ACTION_EMERGENCY + 10);
    rows.Node("algalon big bang soak", When(&IsAlgalonBigBangSoakDue), "algalon big bang soak action",
              Do(&SoakBigBang), ACTION_EMERGENCY + 9);
    rows.Node("algalon big bang external", When(&IsAlgalonBigBangExternalDue), "algalon big bang external action",
              Do(&CastSoakerExternal), ACTION_EMERGENCY + 8);
    rows.Node("algalon big bang hide", When(&IsAlgalonBigBangHideDue), "algalon big bang hide action",
              Walk(Keeping(&HideFromBigBang)), ACTION_EMERGENCY + 7, EncounterRow::Mover);
    rows.Node("algalon cosmic smash", When(&IsAlgalonCosmicSmashDue), "algalon cosmic smash action",
              Walk(Keeping(&DodgeSmash)), ACTION_EMERGENCY + 6, EncounterRow::Mover);
    rows.Node("algalon soaker prep", When(&IsAlgalonSoakerPrepDue), "algalon soaker prep action",
              Do(&CastSoakerPrep), ACTION_EMERGENCY + 5);
    rows.Node("algalon leave black hole", When(&IsAlgalonLeaveBlackHoleDue, 250), "algalon leave black hole action",
              Walk(Keeping(&LeaveBlackHole)), ACTION_EMERGENCY + 4, EncounterRow::Mover);
    rows.Node("algalon soaker rescue", When(&IsAlgalonSoakerRescueDue), "algalon soaker rescue action",
              Do(&CastSoakerRescue), ACTION_EMERGENCY + 3);
    rows.Node("algalon tank defensive", When([](Player* bot) { return GetAlgalonTankCut(bot).spellId; }),
              "algalon tank defensive action", Do(&CastTankCut), ACTION_EMERGENCY + 2);
    rows.Node("algalon explosion cover", When(&IsAlgalonExplosionCoverDue), "algalon explosion cover action",
              Do(&UseExplosionCover), ACTION_EMERGENCY + 1);
    rows.Node("algalon explosion personal", When(&GetAlgalonExplosionPersonal), "algalon explosion personal action",
              Do(&StopAndUsePersonal), ACTION_EMERGENCY);
    rows.Node("algalon spike heal", When(&IsAlgalonSpikeHealDue), "algalon spike heal action", Do(&AnswerSpike),
              ACTION_RAID + 9.6f);
    rows.Node("algalon heal ahead", When(&IsAlgalonHealAheadDue), "algalon heal ahead action", Do(&HealAheadOfHit),
              ACTION_RAID + 9.5f);
    rows.Node("algalon tank heal critical", When(&IsAlgalonTankHealCriticalDue), "algalon tank heal action",
              Do(&HealTanks), ACTION_RAID + 9);
    rows.Node("algalon healer first", When(&IsAlgalonHealerFirstDue), "algalon healer first action",
              Do(&HealUnderLine), ACTION_RAID + 9);
    rows.Node("algalon tank pickup", When(&IsAlgalonTankPickupDue), "algalon tank pickup action", Tank(&TakeBoss),
              ACTION_RAID + 8);
    rows.Node("algalon phase punch swap", When(&AlgalonShouldSwap, 2000), "algalon phase punch swap action",
              Tank(&TakeBoss), ACTION_RAID + 7);
    rows.Node("algalon yield boss", When(&IsAlgalonYieldBossDue, 500), "algalon yield boss action", Do(&YieldBoss),
              ACTION_RAID + 7);
    rows.Node("algalon constellation taunt", When(&IsAlgalonConstellationTauntDue, 1000),
              "algalon constellation taunt action", Tank(&TauntConstellation), ACTION_RAID + 6);
    rows.Node("algalon off tank taunt", When(&IsAlgalonOffTankTauntDue, 1000), "algalon off tank taunt action",
              Do(&TauntOffHealer), ACTION_RAID + 6);
    rows.Node("algalon dark matter tank", When(&IsAlgalonDarkMatterTankDue, 2000), "algalon dark matter tank action",
              Tank(&TankDarkMatter), ACTION_RAID + 5);
    rows.Node("algalon constellation kite", When(&IsAlgalonConstellationKiteDue, 500),
              "algalon constellation kite action", Walk(Keeping(&KiteConstellation)), ACTION_RAID + 4,
              EncounterRow::Mover);
    rows.Node("algalon star team", When(&IsAlgalonStarTeamDue, 1000), "algalon star team action", Tank(&AttackStar),
              ACTION_RAID + 3);
    rows.Node("algalon star mark", When(&IsAlgalonStarMarkDue, 2000), "algalon star mark action", Do(&MarkStar),
              ACTION_RAID + 2);
    rows.Node("algalon threat redirect", When(&IsAlgalonThreatRedirectDue, 500), "algalon threat redirect action",
              Redirect(&RedirectTank, &RedirectBoss), ACTION_RAID + 1);
    e.BetweenPulls(&Rule<&AlgalonInRoom>,
                   [](EncounterBuilder& s)
                   {
                       RaidRowBuilder rows(s);
                       rows.Node("algalon raid position", When(&IsAlgalonRaidPositionDue, 1000),
                                 "algalon raid position action", Walk(Keeping(&HoldSlot)), ACTION_RAID,
                                 EncounterRow::Mover);
                   });
    rows.Node("algalon fire totem", When(&IsAlgalonFireTotemDue, 1000), "algalon fire totem action",
              Do(&RaiseFireTotem), ACTION_RAID + 0.5f);
    rows.Node("algalon shadow aura", When(&IsAlgalonShadowAuraDue, 1000), "algalon shadow aura action",
              Cast("shadow resistance aura", &Self), ACTION_MEDIUM_HEAL + 2.0f);
    rows.Node("algalon tank beacon", When(&IsAlgalonTankBeaconDue, 1000), "algalon tank beacon action",
              Do(&BeaconTank), ACTION_MEDIUM_HEAL + 1.0f);
    rows.Node("algalon tank heal", When(&IsAlgalonTankHealDue), "algalon tank heal action", Do(&HealTanks),
              ACTION_MEDIUM_HEAL + 0.75f);
    rows.Node("algalon rebuff", When(&GetAlgalonRebuff, 1000), "algalon rebuff action", Do(&CastRebuff),
              ACTION_MEDIUM_HEAL + 0.5f);
    rows.Node("algalon light judge", When(&IsAlgalonLightJudgeDue), "algalon light judge action",
              Cast("judgement of light", &FindAlgalon), ACTION_DEFAULT + 0.55f);

    e.Multiplier<RaidVeto>(Family::AnyAction, "algalon leave field", &AlgalonHeldInField);
    e.Multiplier<AlgalonVeto<AlgalonReserve>>(Family::Spell, "algalon cooldown reserve", &AlgalonReservesCooldown);
    e.Multiplier<AlgalonVeto<AlgalonHeal>>(Family::Spell | Family::ReachHeal, "algalon tank healer focus",
                                           &AlgalonHealsAstray);
    e.Multiplier<AlgalonVeto<SpellInfo const*>>(Family::Spell, "algalon hide cast", &AlgalonCastsTooLong);
    e.Block("algalon phase immunity hold", Role::Any, &Rule<&CooldownsHeld>, 0,
            {"ice block", "cloak of shadows", "anti magic shell"});
    e.Block("algalon divine shield reserve", Role::Any, &Rule<&AlgalonEngaged>, 0, {"divine shield"});
    e.Block("algalon avenging wrath hold", Role::Any, &Rule<&AlgalonKeepsFromWrath>, 0, {"avenging wrath"});
    e.Block("algalon forbearance hold", Role::Any, &Rule<&AlgalonKeepsFromForbearance>, 0,
            {"divine protection", "lay on hands"});
    e.Block("algalon phase strip hold", Role::Any, &Rule<&PhaseStripGuarded>, 0, {"hand of protection on party"});
    e.Block("algalon explosion button hold", Role::Any, &Rule<&ExplosionButtonsHeld>, 0,
            {"barkskin", "icebound fortitude", "shamanistic rage", "divine protection"});
    e.Block("algalon explosion cover hold", Role::Any, &Rule<&AlgalonInPhaseOne>, 0, {"divine sacrifice"});
    e.Block("algalon deterrence hold", Role::Any, &Rule<&DeterrenceHeld>, 0, {"deterrence"});
    e.Block("algalon food guard", Role::Any, &Rule<&AlgalonEngaged>, 0, {"eat", "drink"});
    e.Block("algalon shadow aura hold", Role::Any, &Rule<&HoldsShadowAura>, 0,
            {"devotion aura", "retribution aura", "concentration aura", "crusader aura", "sanctity aura",
             "shadow resistance aura", "fire resistance aura", "frost resistance aura"});
    e.Block("algalon fire totem hold", Role::Any, &Rule<&HasJob<&AlgalonEncounterState::fireTotemShaman>>, 0,
            {"mana spring totem", "healing stream totem", "cleansing totem", "set mana spring totem",
             "set healing stream totem", "set cleansing totem"});
    e.Block("algalon light judge hold", Role::Any, &Rule<&HasJob<&AlgalonEncounterState::lightJudge>>, 0,
            {"judgement of wisdom"});
    e.Block("algalon stray frost aura", Role::Any, &Rule<&AlgalonEngaged>, 0, {"frost resistance aura"});
    e.Block("algalon tank healer buffs", Role::Heal, &Rule<&IsAlgalonTankHealer>, 0,
            {"beacon of light on main tank", "sacred shield on main tank", "earth shield on main tank",
             "earth shield on party", "divine hymn"});

    e.Exclusive("algalon big bang hide", Role::Any, &Rule<&AlgalonShouldRunForShelter>, 0,
                {"algalon big bang hide action", "algalon leave black hole action", "algalon cosmic smash action"});
    e.Block("algalon hole wait", Role::Any, &Rule<&AlgalonWaitsInHole>, 0, {"algalon cosmic smash action"});
    e.Block("algalon big bang spell movers", Role::Any, &Rule<&AlgalonHiderInCast>,
            Family::Charge | Family::Blink | Family::Disengage, {"killing spree"});

    e.Block("algalon taunt guard", Role::Any, &Rule<&AlgalonEngaged>, Family::Taunt);
    e.Block("algalon tank form hold", Role::Tank, &Rule<&AlgalonEngaged>, 0, {"caster form"});
    e.Block("algalon class tricks", Role::Any, &Rule<&AlgalonEngaged>, 0, {"tricks of the trade on main tank"});
    e.Block("algalon yield skull", Role::Tank, &Rule<&AlgalonYieldsBoss>, Family::AttackRti);

    e.OwnTargeting("algalon star team", Role::Dps, &Rule<&StarTeamFocused>);

    e.Multiplier<AlgalonVeto<AlgalonSplash>>(Family::AnyAction, "algalon splash hold", &AlgalonSplashesStar);
    e.Multiplier<AlgalonVeto<AlgalonAim>>(Family::Melee | Family::Spell | Family::PetAttack, "algalon target guard",
                                          &AlgalonGuardsTarget);
    e.Multiplier<RaidVeto>(
        Family::Reach | Family::ReachHeal | Family::SetBehind | Family::RearFlank | Family::Charge,
        "algalon walk guard", &AlgalonWalksIntoField);
    e.Multiplier<RaidVeto>(Family::ReachHeal, "algalon heal walk phase guard", &AlgalonPatientInOtherPhase);

    e.OwnMovement("algalon kite movement", Role::Tank, &Rule<&AlgalonHandlerKites>, 0,
                  {"algalon constellation kite action", "algalon big bang hide action", "algalon cosmic smash action",
                   "algalon leave black hole action", "algalon tank pickup action", "algalon phase punch swap action",
                   "algalon constellation taunt action", "algalon dark matter tank action"});

    e.BetweenPulls(&Rule<&AlgalonInRoom>,
                   [](EncounterBuilder& s)
                   {
                       s.OwnMovement("algalon control movement", Role::Ranged | Role::Tank,
                                     &Rule<&AlgalonFormationHolds>, Family::Attack | Family::Reach | Family::ReachHeal);

                       s.OwnMovement("algalon melee staging", Role::Melee, &Rule<&AlgalonMeleeStaged>, Family::Attack);
                   });
    e.Block("algalon melee staging charges", Role::Melee, &Rule<&AlgalonMeleeStaged>, Family::Charge);

    e.OwnMovement("algalon smash hold", Role::Any, &Rule<&SmashHold>, Family::Attack);
    e.Block("algalon smash hold charges", Role::Melee, &Rule<&SmashChargeHold>, Family::Charge);

    e.OwnMovement("algalon far hole", Role::Any, &Rule<&AlgalonHeadsForFarHole>, Family::Attack);
    e.Block("algalon spell walk hold", Role::Ranged, &Rule<&AlgalonWalkEndsInReach>, 0, {"reach spell"});
    e.Block("algalon melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});

    e.BetweenPulls(&Rule<&AlgalonInRoom>, [](EncounterBuilder& s) { s.Tick(AlgalonTickEncounterState); });
    e.OnFightEnd(AlgalonResetEncounterState);
}
}

EncounterDefinition const& UldAlgalonDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_ALGALON, AlgalonGate, &DefineAlgalon);
    return definition;
}
