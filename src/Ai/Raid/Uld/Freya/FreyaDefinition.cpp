/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BossAuraActions.h"
#include "BossAuraTriggers.h"
#include "BossResistanceMultipliers.h"
#include "FreyaArmy.h"
#include "FreyaBurn.h"
#include "FreyaDefensives.h"
#include "FreyaDodges.h"
#include "FreyaGuards.h"
#include "FreyaHealing.h"
#include "FreyaKite.h"
#include "FreyaLashers.h"
#include "FreyaReach.h"
#include "FreyaRoots.h"
#include "FreyaSpores.h"
#include "FreyaTanks.h"
#include "FreyaTargets.h"
#include "FreyaTremor.h"
#include "RaidTankDefensive.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"

using namespace UldFreya;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr float ULDUAR_FREYA_CONSERVATORY_RADIUS = 256.0f;

bool InConservatory(Player* bot)
{
    return bot->GetExactDist(ULDUAR_FREYA_TANK_ANCHOR) <= ULDUAR_FREYA_CONSERVATORY_RADIUS;
}

void DefineFreya(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("freya near nature bomb", When(&NearNatureBomb), "freya move away nature bomb", Walk(&LeaveNatureBomb),
              ACTION_RAID + 4);
    rows.Node("freya tank nature bomb", When(&TankByNatureBomb), "freya tank nature bomb", Walk(&DragOffNatureBomb),
              ACTION_RAID + 4);
    rows.Node("freya nature fury bail", When(&FuryNearRaid), "freya nature fury bail", Walk(&CarryFuryAway),
              ACTION_RAID + 4);
    rows.Node("freya step out of sunbeam", When(&SunbeamToLeave), "freya step out of sunbeam",
              Walk(&LeaveSunbeamTarget), ACTION_RAID + 4);
    rows.Node("freya add tank defensive", When(&AddTankDefensive), "freya add tank defensive",
              Do(&PressAddTankDefensive), ACTION_RAID + 4);
    rows.Node("freya add tank external", When(&ExternalToGive), "freya add tank external", Do(&GiveExternal),
              ACTION_RAID + 4);
    rows.Node("freya lasher about to blow", When(&LasherAboutToBlow), "freya lasher about to blow",
              Walk(&LeaveLasherBlast), ACTION_RAID + 3);
    rows.Node("freya kite snaplasher", When(&InKiteRing), "freya kite snaplasher", Walk(&RunFromSnaplasher),
              ACTION_RAID + 3);
    rows.Node("freya frost nova lashers", When(&LashersToNova), "freya frost nova lashers",
              Cast("frost nova", &LashersToNova), ACTION_RAID + 2);
    rows.Node("freya trap lashers", When(&LashersToTrap), "freya trap lashers", Cast("frost trap", &LashersToTrap),
              ACTION_RAID + 2);
    rows.Node("freya army walk", When(&OffArmyCamp), "freya army walk", Walk(&WalkToArmyCamp), ACTION_RAID + 2);
    rows.Node("freya summon army", When(&ArmyToCast), "freya summon army", Cast("army of the dead", &ArmyToCast),
              ACTION_RAID + 2);
    rows.Node("freya ranged camp", When(&OffRangedCamp), "freya ranged camp", Walk(&GatherAtCamp), ACTION_RAID);
    rows.Node("freya reach held pack", When(&HeldPackOutOfReach), "freya reach held pack", Walk(&WalkToHeldPack),
              ACTION_RAID + 1);
    rows.Node("freya reach gift", When(&GiftPastLashers), "freya reach gift", Walk(&WalkToGift), ACTION_RAID + 1);
    rows.Node("freya reach lasher tank", When(&TankOutOfHealReach), "freya reach lasher tank", Walk(&WalkToTank),
              ACTION_RAID + 1);
    rows.Node("freya move to healing spore trigger", When(&SporeWalkDue), "freya move to healing spore action",
              Walk(&WalkToSpore), ACTION_RAID + 2);
    rows.Node("freya tank adds", When(&HoldsAdds), "freya tank adds", HoldAdds(), ACTION_RAID + 1);
    rows.Node("freya tank hold freya", When(&FreyaOffAnchor), "freya tank hold freya", Walk(&BringFreyaBack),
              ACTION_RAID + 1);
    rows.Node("freya redirect threat", When(&Redirects), "freya redirect threat", Do(&RedirectThreat),
              ACTION_RAID + 1);
    rows.Node("freya set dps priority", When(&PicksTargets), "freya set dps priority", Tank(&AttackPriority),
              ACTION_RAID);
    rows.Node("freya go round pools", When(&RoundPoolsDue), "freya go round pools", Walk(&GoRoundPools),
              ACTION_MOVE - 1);
    e.BetweenPulls(Rule<&InConservatory>,
                   [](EncounterBuilder& s)
                   {
                       s.Node(
                           "freya nature resistance trigger", [](PlayerbotAI* botAI) -> Trigger*
                           { return new BossNatureResistanceTrigger(botAI, "freya"); },
                           "freya nature resistance action", [](PlayerbotAI* botAI) -> Action*
                           { return new BossNatureResistanceAction(botAI, "freya"); }, ACTION_RAID);
                       s.Node(
                           "freya fire resistance trigger", [](PlayerbotAI* botAI) -> Trigger*
                           { return new BossFireResistanceTrigger(botAI, "freya"); },
                           "freya fire resistance action", [](PlayerbotAI* botAI) -> Action*
                           { return new BossFireResistanceAction(botAI, "freya"); }, ACTION_RAID);
                   });
    rows.Node("freya free rooted ally", When(&AllyToFree), "freya free rooted ally", Do(&FreeAlly), ACTION_RAID + 5);
    e.BetweenPulls(Rule<&InConservatory>,
                   [](EncounterBuilder& s)
                   {
                       RaidRowBuilder between(s);
                       between.Node("freya break iron roots", When(&Rooted), "freya break iron roots",
                                    Tank(&BreakRoots), ACTION_RAID + 5);
                       between.Node("freya dodge unstable sun beam", When(&InSunBeam),
                                    "freya dodge unstable sun beam", Walk(&LeaveSunBeam), ACTION_RAID + 4);
                   });
    rows.Node("freya ground tremor hold cast", When(&CastingIntoTremor), "freya ground tremor hold cast",
              Do(&StopCastForTremor), ACTION_EMERGENCY + 2);

    e.OwnTargeting("freya disable automatic targeting", Role::Dps, Rule<&OwnsTargets>, Family::DpsAssist);
    e.OwnTargeting("freya disable automatic targeting", Role::Tank, Rule<&OwnsTargets>, Family::TankAssist);
    e.Multiplier<RaidVeto>(Family::Melee | Family::Spell, "freya trio sync", &VetoTrioFinisher);
    e.Multiplier<RaidVeto>(Family::AnyAction, "freya lasher finish aoe", &VetoAoeOnFinishingPack);
    e.Multiplier<RaidVeto>(Family::Spell, "freya lasher trap reserve", &VetoExplosiveTrap);
    e.Multiplier<RaidVeto>(Family::Spell, "freya army rune reserve", &VetoArmyRunes);
    e.Block("freya avoid aoe hold", Role::Any, Rule<&FreyaUp>, Family::AvoidAoe);
    e.Block("freya gift dot hold", Role::Dps, Rule<&TargetsGift>, Family::DebuffOnAttacker);
    e.Block("freya lasher taunt reserve", Role::Tank, Rule<&TargetsLasher>, 0,
            {"hand of reckoning", "righteous defense", "taunt", "growl", "dark command", "death grip", "mocking blow"});
    e.Block("freya area taunt hold", Role::Tank, Rule<&FreyaUp>, 0, {"challenging shout", "challenging roar"});
    e.Block("freya righteous defense hold", Role::Tank, Rule<&TargetOnOtherTank>, 0, {"righteous defense"});
    e.Block("freya add tank defensive hold", Role::Tank, Rule<&AddTankSavesDefensives>, 0, HeldTankDefensiveNames());
    e.Multiplier<RaidVeto>(Family::Spell, "freya add tank external hold", &VetoHeldExternal);
    e.Block("freya nature bomb melee guard", Role::Melee, Rule<&MeleeNearBomb>, 0, {"set behind"});
    e.Multiplier<RaidVeto>(Family::Reach | Family::ReachHeal | Family::Charge, "freya pool reach guard",
                           &VetoReachThroughPool);
    e.Block("freya sun beam behind guard", Role::Melee, Rule<&BehindEndsInBeam>, Family::SetBehind);
    e.Block("freya spore cover behind guard", Role::Melee, Rule<&BehindLeavesCover>, Family::SetBehind);
    e.Block("freya lasher blast reach guard", Role::Melee, Rule<&ReachEndsInBlast>, Family::Charge, {"reach melee"});
    e.Block("freya lasher blast behind guard", Role::Melee, Rule<&BehindEndsInBlast>, Family::SetBehind);
    e.Block("freya snaplasher kite reach guard", Role::Melee, Rule<&ReachEndsInKite>, Family::Charge, {"reach melee"});
    e.Block("freya snaplasher kite behind guard", Role::Melee, Rule<&BehindEndsInKite>, Family::SetBehind);
    e.Block("freya burn stand", Role::Melee, Rule<&StandsInBurn>, Family::SetBehind | Family::MoveOutOfEnemyContact);
    e.Block("freya burn reach guard", Role::Melee, Rule<&HoldsBurnReach>, Family::Charge, {"reach melee"});
    e.Block("freya burn tank stand", Role::Tank, Rule<&TanksBurn>, Family::TankFace);
    e.Block("freya tank wait", Role::Tank, Rule<&WaitsForBoss>, Family::TankFace, {"reach melee"});
    e.Block("freya melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});
    rows.KeepStandingWalk("freya standing walk");
    e.Multiplier<RaidVeto>(Family::Spell, "freya ground tremor cast gate", &VetoCastIntoTremor);
    e.BetweenPulls(Rule<&InConservatory>, [](EncounterBuilder& s)
                   { s.Multiplier<BossNatureAspectHoldMultiplier>(Family::Spell, "freya"); });

    e.Tick(&TickFreya);
}
}

EncounterDefinition const& UldFreyaDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_FREYA, BossStateGate, &DefineFreya);
    return definition;
}
