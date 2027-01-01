/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BossAuraActions.h"
#include "BossAuraTriggers.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"
#include "VezaxAnimus.h"
#include "VezaxBurst.h"
#include "VezaxCamp.h"
#include "VezaxCrash.h"
#include "VezaxHolds.h"
#include "VezaxInterrupts.h"
#include "VezaxMark.h"
#include "VezaxState.h"
#include "VezaxSurvival.h"

using namespace UldVezax;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr float ULDUAR_VEZAX_NEAR_RADIUS = 110.0f;

constexpr VezaxTankBuff BEACON{"beacon of light", true};
constexpr VezaxTankBuff SACRED_SHIELD{"sacred shield"};

bool NearVezax(Player* bot) { return bot->GetExactDist(ULDUAR_VEZAX_ANCHOR) <= ULDUAR_VEZAX_NEAR_RADIUS; }
bool Engaged(Player* bot) { return ViewOf(bot).engaged; }

void DefineVezax(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("vezax shadow crash dodge", When(&CrashDodgeDue), "vezax shadow crash dodge action", Walk(&DodgeCrash),
              ACTION_EMERGENCY + 9, EncounterRow::Mover);
    rows.Node("vezax searing flames interrupt", When(&SearingFlamesInterruptDue),
              "vezax searing flames interrupt action", Do(&InterruptSearingFlames), ACTION_EMERGENCY + 8);
    rows.Node("vezax mark of the faceless break", When(&MarkedAllyClose), "vezax mark of the faceless break action",
              Walk(&LeaveMarkedAlly), ACTION_EMERGENCY + 7, EncounterRow::Mover);
    rows.Node("vezax mark of the faceless", When(&MarkWalkDue), "vezax mark of the faceless action",
              Walk(&WalkToMarkSpot), ACTION_EMERGENCY + 6, EncounterRow::Mover);
    rows.Node("vezax surge of darkness", When(&SurgeOnTank), "vezax surge of darkness action", Do(&DefendAgainstSurge),
              ACTION_EMERGENCY + 5);
    rows.Node("vezax late surge external", When(&LateSurgeExternalDue), "vezax late surge external action",
              Do(&CastLateSurgeExternal), ACTION_EMERGENCY + 4);
    e.BetweenPulls(Rule<&HushedPetOut>,
                   [](EncounterBuilder& s)
                   {
                       RaidRowBuilder always(s);
                       always.Node("vezax damage hold", When(&DamageHoldDue), "vezax damage hold action",
                                   Do(&HoldDamage), ACTION_RAID + 8);
                   });
    rows.Node("vezax animus redirect", When(&AnimusRedirectTank), "vezax animus redirect action", Do(&RedirectAnimus),
              ACTION_RAID + 7);
    rows.Node("vezax saronite animus", When(&AnimusToSwitchTo), "vezax saronite animus action", Tank(&AttackAnimus),
              ACTION_RAID + 6);
    rows.Node("vezax hold target", When(&HoldTargetDue), "vezax hold target action", Tank(&AttackVezax),
              ACTION_RAID + 5);
    rows.Node("vezax animus bring back", When(&TankToBringAnimusTo), "vezax animus bring back action",
              Walk(&BringAnimusBack), ACTION_RAID + 4, EncounterRow::Mover);
    rows.Node("vezax animus melee spot", When(&AnimusMeleeSpotDue), "vezax animus melee spot action",
              Walk(&WalkToAnimusMeleeSpot), ACTION_RAID + 3, EncounterRow::Mover);
    rows.Node("vezax shadow crash soak", When(&FieldToSoak, 2000), "vezax shadow crash soak action", Walk(&SoakField),
              ACTION_RAID + 2, EncounterRow::Mover);
    e.BetweenPulls(Rule<&NearVezax>,
                   [](EncounterBuilder& s)
                   {
                       s.Node(
                           "vezax shadow resistance",
                           [](PlayerbotAI* botAI) -> Trigger*
                           { return new BossShadowResistanceTrigger(botAI, "general vezax"); },
                           "vezax shadow resistance action",
                           [](PlayerbotAI* botAI) -> Action*
                           { return new BossShadowResistanceAction(botAI, "general vezax"); },
                           ACTION_RAID + 1);
                   });
    rows.Node("vezax raid position", When(&CampWalkDue, 2000), "vezax raid position action", Walk(&WalkToCamp),
              ACTION_RAID, EncounterRow::Mover);
    rows.Node("vezax tank beacon", When(BEACON), "vezax tank beacon action", Cast(BEACON.spell, BEACON),
              ACTION_CRITICAL_HEAL + 7);
    rows.Node("vezax tank sacred shield", When(SACRED_SHIELD), "vezax tank sacred shield action",
              Cast(SACRED_SHIELD.spell, SACRED_SHIELD), ACTION_CRITICAL_HEAL + 2);

    e.Block("vezax tank buffs on the holder", Role::Heal, Rule<&HolderTakesTankBuffs>, 0,
            {"beacon of light on main tank", "sacred shield on main tank"});

    e.Block("vezax late surge externals hold", Role::Heal, Rule<&HoldsExternalsForLateSurge>, 0,
            {"pain suppression", "pain suppression on party", "guardian spirit on party"});

    e.OwnMovement("vezax control movement multiplier", Role::Ranged | Role::MainTank, Rule<&InFormation>,
                  Family::Attack | Family::Reach | Family::ReachHeal);

    e.OwnMovement("vezax animus melee movement multiplier", Role::Melee, Rule<&AnimusPhase>);

    e.Block("vezax set behind hold", Role::Melee, Rule<&LooksOffVictim>, Family::SetBehind);

    e.Block("vezax mark reach hold", Role::Melee, Rule<&ReachMeleeMeetsMark>, Family::Charge, {"reach melee"});

    e.Block("vezax main tank anchor hold", Role::MainTank, Rule<&AnimusOffAnchor>, Family::Charge, {"reach melee"});

    e.Block("vezax melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});

    e.Block("vezax shadow crash walk hold", Role::Any, Rule<&ReachSpellMeetsCrash>, 0, {"reach spell"});

    e.OwnMovement("vezax mark walk wait", Role::Any, Rule<&MarkWalkMeetsCrash>, Family::Attack,
                  {"vezax shadow crash dodge action"});

    e.OwnMovement("vezax mark spot hold", Role::Any, Rule<&TakesMarkAway>, Family::Attack,
                  {"vezax shadow crash dodge action", "vezax mark of the faceless action"});

    e.Block("vezax shadow word: death hold", Role::Any, Rule<&CarriesProfoundDarkness>, 0, {"shadow word: death"});

    e.Multiplier<RaidVeto>(Family::Spell, "vezax suppress life tap multiplier", &VetoLifeTap);

    e.OwnTargeting("vezax target guard multiplier", Role::Any, Rule<&Engaged>,
                   Family::DpsAssist | Family::TankAssist | Family::DebuffOnAttacker);

    e.Block("vezax hard mode hold", Role::Any, Rule<&HardModePending>, 0, {"heroism", "bloodlust", "starfall"});
    e.Block("vezax animus lust hold", Role::Any, Rule<&LustWaitsForTankLead>, 0, {"heroism", "bloodlust"});
    e.Multiplier<VezaxBurstForAnimusMultiplier>(Family::AnyAction);

    e.Block("vezax area hold", Role::Any, Rule<&AreaDamageHeld>, 0,
            {"avenger's shield", "blade flurry", "bladestorm", "blast wave", "blizzard", "blood boil",
             "chain lightning", "cleave", "cone of cold", "consecration", "corpse explosion", "death and decay",
             "divine storm", "dragon's breath", "explosive trap", "fan of knives", "fire elemental totem",
             "fire elemental totem melee", "fire nova", "flamestrike", "frost nova", "hammer of the righteous",
             "holy nova", "holy wrath", "howling blast", "hurricane", "immolation aura", "killing spree",
             "living bomb", "magma totem", "mind sear", "multi-shot", "pestilence", "rain of fire",
             "seed of corruption", "shadowflame", "shadowfury", "shockwave", "starfall", "sweeping strikes",
             "swipe (bear)", "swipe (cat)", "thunder clap", "thunderstorm", "typhoon", "volley",
             "whirlwind"});

    e.Block("vezax damage hold", Role::Any, Rule<&DamageHeld>,
            Family::Melee | Family::PetAttack | Family::Charge | Family::DpsAoe | Family::AggressiveTarget |
                Family::AttackAnything | Family::AttackLeastHp | Family::AttackRti,
            {"army of the dead", "dancing rune weapon", "feral spirit", "fire elemental totem", "force of nature",
             "magma totem", "mirror image", "searing totem", "summon gargoyle"});
    e.Multiplier<VezaxDamageHoldMultiplier>(Family::Spell);

    e.Block("vezax save redirects for the animus", Role::Any, Rule<&AnimusDue>, 0,
            {"misdirection on main tank", "tricks of the trade on main tank"});

    e.Multiplier<RaidVeto>(Family::Melee | Family::Spell, "vezax hold cast outside field multiplier",
                           &VetoCastOutsideField);

    e.Multiplier<RaidVeto>(Family::Melee | Family::Spell, "vezax threat multiplier", &VetoPastHolder);

    e.Tick(TickVezax);
    e.OnFightEnd(ResetVezax);
}
}

EncounterDefinition const& UldVezaxDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_VEZAX, BossStateGate, &DefineVezax);
    return definition;
}
