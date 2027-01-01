/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BossAuraActions.h"
#include "BossAuraTriggers.h"
#include "Creature.h"
#include "MimironActions.h"
#include "MimironApproach.h"
#include "MimironBarrage.h"
#include "MimironBuffs.h"
#include "MimironCore.h"
#include "MimironDodges.h"
#include "MimironHandover.h"
#include "MimironRaidCover.h"
#include "MimironSpread.h"
#include "MimironTanks.h"
#include "MimironTargets.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"

using namespace UldMimiron;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool FireFight(Player* bot) { return ViewOf(bot).firefighter && ViewOf(bot).Engaged(); }

bool MeleeSector(Player* bot)
{
    MimironView const& view = ViewOf(bot);
    return !view.ranged &&
           ((view.firefighter && (view.Phase2() || view.phase4)) || BarrageUp(view.vx001));
}

bool PriestManaHeld(Player* bot)
{
    return bot->getClass() == CLASS_PRIEST && PlayerbotAI::IsHeal(bot) && FirefighterOn(bot) && !ViewOf(bot).phase4;
}

bool ShadowfiendHeld(Player* bot)
{
    if (!PriestManaHeld(bot))
        return false;

    if (ViewOf(bot).Phase3() || ViewOf(bot).Engaged())
        return ViewOf(bot).Phase3();

    Creature* const staging = StagingFocus(bot);
    return staging && (staging->GetEntry() == NPC_AERIAL_COMMAND_UNIT || staging->GetVehicleBase());
}

bool InPhase4(Player* bot) { return ViewOf(bot).phase4; }

void DefineMimiron(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("mimiron p3wx2 laser barrage trigger", When(&BarrageDue), "mimiron p3wx2 laser barrage action",
              Run(&RunFromBarrage), ACTION_RAID + 7);
    rows.Node("mimiron shock blast trigger", When(&ShockDue), "mimiron shock blast action", Run(&DodgeShock),
              ACTION_RAID + 5.5f);
    e.BetweenPulls(Rule<&NearRoom>,
                   [](EncounterBuilder& s)
                   {
                       s.Node(
                           "mimiron fire resistance trigger",
                           [](PlayerbotAI* botAI) -> Trigger*
                           { return new BossFireResistanceTrigger(botAI, "mimiron"); },
                           "mimiron fire resistance action",
                           [](PlayerbotAI* botAI) -> Action*
                           { return new BossFireResistanceAction(botAI, "mimiron"); },
                           ACTION_RAID);
                   });
    e.BetweenPulls(Rule<&InRoom>,
                   [](EncounterBuilder& s)
                   {
                       RaidRowBuilder rows(s);
                       rows.Node("mimiron opening pocket trigger", When(&OpeningPocketDue),
                                 "mimiron opening pocket action", Walk(&WalkToOpeningPocket), ACTION_RAID);
                       s.Block("mimiron opening follow hold", Role::Any, Rule<&OpeningPocketHeld>, 0, {"follow"});
                   });
    rows.Node("mimiron frost resistance trigger", When(&FrostResistanceDue), "mimiron frost resistance action",
              Do(&CastFrostResistance), ACTION_RAID);
    rows.Node("mimiron phase 1 positioning trigger", When(&DisperseDue), "mimiron phase 1 positioning action",
              Walk(&SetDisperse), ACTION_RAID);
    rows.Node("mimiron arc spread trigger", When(&SpreadWalkDue), "mimiron arc spread action", Run(&WalkToSlot),
              ACTION_RAID);
    rows.Node("mimiron aerial command unit trigger", WhenOffPick(&LooseAcuFocus),
              "mimiron aerial command unit action", AttackPick(&LooseAcuFocus), ACTION_RAID);
    rows.Node("mimiron rocket strike trigger", When(&RocketDue), "mimiron rocket strike action", Run(&DodgeRocket),
              ACTION_RAID + 5);
    rows.Node("mimiron phase 4 focus trigger", When(&Phase4FocusDue), "mimiron phase 4 focus action",
              Tank(&HoldPhase4Focus), ACTION_RAID);
    rows.Node("mimiron magnetic core trigger", When(&CoreRunDue), "mimiron magnetic core action", Run(&RunCore),
              ACTION_RAID + 1);
    rows.Node("mimiron plasma blast defensive trigger", When(&PlasmaDue), "mimiron plasma blast defensive action",
              Do(&CoverPlasma), ACTION_RAID + 6);
    rows.Node("mimiron raid cover trigger", When(&SacrificeDue), "mimiron raid cover action", Do(&CastSacrifice),
              ACTION_EMERGENCY + 8);
    rows.Node("mimiron redirect threat trigger", When(&RedirectDue), "mimiron redirect threat action",
              Redirect(&RedirectTank, &RedirectDump), ACTION_RAID + 1);
    rows.Node("mimiron set dps priority trigger", When(&DpsPriorityDue), "mimiron set dps priority action",
              Fight(&AttackKillTarget), ACTION_RAID);
    rows.Node("mimiron proximity mine trigger", When(&MineDue), "mimiron proximity mine action", Run(&StepOffMine),
              ACTION_RAID - 1);
    rows.Node("mimiron unreachable trigger", When(&UnreachableDue), "mimiron unreachable step action",
              Run(&StepToUnreachable), ACTION_RAID + 2);
    rows.Node("mimiron bomb bot trigger", When(&BombBotDue), "mimiron bomb bot action", Run(&DodgeBombBot),
              ACTION_RAID + 2);
    rows.Node("mimiron bomb tank form trigger", When(&BombTankFormDue), "mimiron bomb tank form action",
              Do(&TakeBearForm), ACTION_RAID + 5.5f);
    rows.Node("mimiron bomb bot taunt trigger", When(&BombBotTauntDue), "mimiron bomb bot taunt action",
              TauntBombBot(), ACTION_RAID + 5);
    rows.Node("mimiron bomb tank hold trigger", When(&BombTankHoldDue), "mimiron bomb tank hold action",
              Do(&DropTarget), ACTION_RAID);
    rows.Node("mimiron junk bot taunt trigger", When(&JunkBotTauntDue), "mimiron junk bot taunt action",
              Do(&TauntJunkBot), ACTION_RAID + 5);
    rows.Node("mimiron junk bot hold trigger", When(&JunkBotHoldDue), "mimiron junk bot hold action",
              AttackPick(&JunkBotToHold), ACTION_RAID);
    rows.Node("mimiron slow bomb bot trigger", When(&SnareDue), "mimiron slow bomb bot action", Do(&SnareBombBot),
              ACTION_RAID + 2);
    rows.Node("mimiron pet control trigger", When(&PetControlDue), "mimiron pet control action", Do(&CommandPet),
              ACTION_RAID);
    rows.Node("mimiron dodge flames trigger", When(&FlamesDodgeDue), "mimiron dodge flames action", Run(&DodgeFlames),
              ACTION_RAID + 4);
    rows.Node("mimiron approach target trigger", When(&ApproachDue), "mimiron approach target action",
              Run(&ApproachTarget), ACTION_RAID - 2);
    rows.Node("mimiron frost bomb trigger", When(&FrostBombDue), "mimiron frost bomb action", Run(&DodgeFrostBomb),
              ACTION_RAID + 6);
    rows.Node("mimiron fire bot trigger", When(&FireBotDue), "mimiron fire bot action", Run(&DodgeFireBot),
              ACTION_RAID + 3);
    e.BetweenPulls(Rule<&DisperseSet>,
                   [](EncounterBuilder& s)
                   {
                       RaidRowBuilder rows(s);
                       rows.Node("mimiron reset encounter state trigger", When(&DisperseResetDue, 5000),
                                 "mimiron reset encounter state action", Do(&ResetDisperse), ACTION_RAID);
                   });

    e.OwnTargeting("mimiron target guard", Role::NonTank, Rule<&OwnsTargets>, Family::DpsAssist);
    e.OwnTargeting("mimiron phase 4 tank target guard", Role::MainTank, Rule<&InPhase4>);
    e.OwnTargeting("mimiron phase 4 acu tank target guard", Role::Tank, Rule<&IsPhase4AcuTank>);
    e.OwnTargeting("mimiron aerial command unit tank target guard", Role::Tank, Rule<&HasLooseAcuFocus>);
    e.OwnTargeting("mimiron junk bot holder target guard", Role::MainTank, Rule<&IsJunkBotHolder>);
    e.OwnTargeting("mimiron bomb tank target guard", Role::Tank, Rule<&IsBombTank>,
                   Family::DpsAssist | Family::TankAssist | Family::DpsAoe | Family::AggressiveTarget |
                       Family::AttackAnything | Family::AttackLeastHp | Family::AttackRti);
    e.Block("mimiron bomb tank hold", Role::Tank, Rule<&IsBombTank>,
            Family::Reach | Family::Charge | Family::TankFace | Family::SetBehind | Family::Follow |
                Family::CombatFormationMove | Family::Taunt,
            {"caster form"});
    e.Block("mimiron charge guard", Role::Any, Rule<&LethalWindow>, Family::Charge, {"reach melee", "killing spree"});
    e.Block("mimiron avoid aoe guard", Role::Any, Rule<&FireFight>, 0, {"avoid aoe"});
    e.Block("mimiron revive pet hold", Role::Any, Rule<&FirefighterOn>, 0, {"revive pet"});
    e.Block("mimiron formation guard", Role::Any, Rule<&FormationHeld>, Family::CombatFormationMove);
    e.Multiplier<RaidVeto>(Family::TankFace | Family::Reach, "mimiron tank anchor guard", &VetoTankMove);
    e.Block("mimiron drink guard", Role::Any, Rule<&NearFire>, 0, {"drink", "eat"});
    e.Block("mimiron handover drink hold", Role::Any, Rule<&HandoverDrinkHeld>, 0, {"drink", "eat"});
    e.Block("mimiron handover follow hold", Role::Any, Rule<&HandoverFollowHeld>, 0, {"follow"});
    e.Block("mimiron frost bomb guard", Role::Any, Rule<&NearFrostBomb>, Family::Charge | Family::CombatFormationMove,
            {"reach melee", "reach spell", "reach party member to heal", "set behind", "follow", "killing spree",
             "mimiron approach target action"});
    e.Block("mimiron frost bomb charge guard", Role::Any, Rule<&ChargesIntoFrostBomb>, Family::Charge);
    e.Block("mimiron fire hold guard", Role::Any, Rule<&HeldByFire>, 0,
            {"reach melee", "reach spell", "reach party member to heal", "set behind", "follow",
             "mimiron approach target action"});
    e.Block("mimiron rocket guard", Role::Any, Rule<&NearRocket>, 0,
            {"reach melee", "reach spell", "reach party member to heal", "set behind", "follow",
             "mimiron approach target action"});
    e.Block("mimiron bomb bot guard", Role::Any, Rule<&NearBombBotBlast>, 0,
            {"reach melee", "reach spell", "reach party member to heal", "set behind", "follow",
             "mimiron approach target action"});
    e.Multiplier<RaidVeto>(Family::AnyAction, "mimiron fire bot aoe guard", &VetoSplashNearFireBots);
    e.Multiplier<RaidVeto>(Family::AnyAction, "mimiron plasma defensive hold", &VetoTankDefensive);
    e.Block("mimiron paladin aura", Role::Any, Rule<&HoldsFrostResistance>, 0,
            {"devotion aura", "retribution aura", "concentration aura", "crusader aura", "sanctity aura",
             "shadow resistance aura", "fire resistance aura", "mimiron fire resistance action"});
    e.Block("mimiron storm cooldown hold", Role::Any, Rule<&RaidDropping>, 0, {"divine hymn", "power infusion"});
    e.Block("mimiron sacrifice hold", Role::Any, Rule<&SacrificeHeld>, 0, {"divine sacrifice"});
    e.Block("mimiron hymn of hope hold", Role::Heal, Rule<&PriestManaHeld>, 0, {"hymn of hope"});
    e.Block("mimiron shadowfiend hold", Role::Heal, Rule<&ShadowfiendHeld>, 0, {"shadowfiend"});
    e.Block("mimiron vx001 facing guard", Role::Any, Rule<&MeleeSector>, Family::TankFace, {"set behind"});
    e.Block("mimiron flier reach guard", Role::Any, Rule<&ReachesForFlier>, 0, {"reach melee"});
    e.Block("mimiron melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});
    e.Block("mimiron healer spell walk hold", Role::Heal, Rule<&HasSlot>, 0, {"reach spell"});
    rows.KeepStandingWalk("mimiron standing walk");

    e.Tick(&TickMimironEncounter);
}
}

EncounterDefinition const& UldMimironDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_MIMIRON, BossStateGate, &DefineMimiron);
    return definition;
}
