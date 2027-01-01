/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaPositions.h"
#include "AuriayaTanks.h"
#include "AuriayaTargets.h"
#include "RaidAntiFear.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"

using namespace UldAuriaya;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr float PRE_PULL_FORM_PRIORITY = ACTION_NORMAL - 1.0f;
constexpr float SENTRY_COOLDOWN_PRIORITY = ACTION_MOVE - 1.0f;

class AuriayaAntiFearAction : public RaidAntiFearAction
{
public:
    using RaidAntiFearAction::RaidAntiFearAction;

protected:
    bool FearWindowActive() override { return ViewOf(bot).boss; }
};

class AuriayaAntiFearTotemGuard : public RaidAntiFearTotemGuardMultiplier
{
public:
    using RaidAntiFearTotemGuardMultiplier::RaidAntiFearTotemGuardMultiplier;

protected:
    bool FearWindowActive() override { return ViewOf(bot).boss; }
};

bool FearCounterReady(Player* bot) { return ViewOf(bot).boss && RaidAntiFearReady(AiOf(bot), bot); }

void DefineAuriaya(EncounterBuilder& e)
{
    e.BetweenPulls(Rule<&NearHerRoom>,
                   [](EncounterBuilder& s)
                   {
                       RaidRowBuilder rows(s);
                       rows.Node("auriaya fall from floor trigger", When(&BelowFloor),
                                 "auriaya fall from floor action", Do(&ReturnToFloor), ACTION_RAID + 4);
                       s.Node<AuriayaPrePullBearFormTrigger>("dire bear form", PRE_PULL_FORM_PRIORITY);
                   });

    RaidRowBuilder rows(e);
    e.Node<AuriayaBearFormTrigger>("dire bear form", ACTION_RAID + 5);
    rows.Node("auriaya off tank brace trigger", When(&BraceDue), "auriaya off tank brace action", Do(&Brace),
              ACTION_RAID + 4);
    rows.Node("auriaya sentry taunt trigger", When(&SentryTauntDue), "auriaya sentry taunt action",
              Tank(&TauntSentry), ACTION_RAID + 3, EncounterRow::Mover);
    rows.Node("auriaya main tank sentry trigger", When(&MainTankSentryDue), "auriaya main tank sentry action",
              Tank(&HoldHerAndTauntSentry), ACTION_RAID + 3);
    rows.Node("auriaya seeping essence trigger", When(&InPool), "auriaya seeping essence action",
              MoveTo(&PoolEscape), ACTION_RAID + 2, EncounterRow::Mover);
    rows.Node(
        "auriaya anti fear trigger", When(&FearCounterReady), "auriaya anti fear action",
        [](PlayerbotAI* botAI, std::string const& name) { return new AuriayaAntiFearAction(botAI, name); },
        ACTION_RAID + 2);
    rows.Node("auriaya set dps priority trigger", When(&MayOpenFire), "auriaya set dps priority action",
              Tank(&AttackFocus), ACTION_RAID + 1);
    rows.Node("auriaya off tank target trigger", When(&OffTankPick), "auriaya off tank target action",
              AttackPick(&OffTankPick), ACTION_RAID + 1);
    rows.Node("auriaya raid position trigger", When(&AnchorWalk), "auriaya raid position action",
              MoveTo(&AnchorWalk), ACTION_RAID, EncounterRow::Mover);
    rows.Node("auriaya sentry cooldown trigger", When(&SentryCooldown), "auriaya sentry cooldown action",
              Do(&BurstSentry), SENTRY_COOLDOWN_PRIORITY);

    e.OwnTargeting("auriaya movement guard multiplier", Role::NonTank, Rule<&Engaged>, Family::DpsAssist);
    e.OwnTargeting("auriaya off tank target guard", Role::Tank, Rule<&HoldsSentries>, Family::TankAssist);
    e.OwnTargeting("auriaya main tank target guard", Role::MainTank, Rule<&MainTankAlone>, Family::TankAssist);
    e.OwnMovement("auriaya movement guard multiplier", Role::MainTank | Role::Ranged, Rule<&Engaged>,
                  Family::Attack | Family::Reach | Family::ReachHeal);
    e.Block("auriaya avoid aoe hold", Role::Any, Rule<&Engaged>, Family::AvoidAoe);
    e.Block("auriaya pool behind guard", Role::Melee, Rule<&BehindMeetsPool>, Family::SetBehind);
    e.Block("auriaya tank face hold", Role::Tank, Rule<&HasNobodyToTurn>, Family::TankFace);
    e.Block("auriaya bear form hold", Role::Tank, Rule<&InBearForm>, 0, {"caster form"});
    e.Block("auriaya natures grasp hold", Role::Tank, Rule<&OutOfForm>, 0, {"nature's grasp"});
    e.Multiplier<AuriayaAntiFearTotemGuard>(Family::Spell, "auriaya anti fear totem guard multiplier");
    e.Multiplier<RaidVeto>(Family::Reach | Family::ReachHeal, "auriaya floor reach hold", &VetoReachBelowFloor);
    e.Block("auriaya melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});
    rows.KeepStandingWalk("auriaya standing walk");
}
}

EncounterDefinition const& UldAuriayaDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_AURIAYA, BossStateGate, &DefineAuriaya);
    return definition;
}
