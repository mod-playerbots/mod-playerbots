/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BossAuraActions.h"
#include "BossAuraTriggers.h"
#include "IgnisHazards.h"
#include "IgnisKite.h"
#include "IgnisTanks.h"
#include "IgnisTargets.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"

using namespace UldIgnis;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr float ULDUAR_IGNIS_NEAR_RADIUS = 211.0f;

bool NearIgnis(Player* bot) { return bot->GetExactDist(ULDUAR_IGNIS_BOSS_ANCHOR) <= ULDUAR_IGNIS_NEAR_RADIUS; }

bool IsPlacedTank(Player* bot)
{
    Unit* boss = ViewOf(bot).boss;
    return boss && (PlayerbotAI::IsMainTank(bot) ? boss->GetVictim() == bot : HeldConstruct(bot) != nullptr);
}

bool IsHeldTank(Player* bot) { return Engaged(bot) && IsPlacedTank(bot); }

bool LeavesHisFacing(Player* bot)
{
    return Engaged(bot) && (ViewOf(bot).boss->GetVictim() != bot || IsPlacedTank(bot));
}

void DefineIgnis(EncounterBuilder& e)
{
    e.BetweenPulls(Rule<&NearIgnis>,
                   [](EncounterBuilder& s)
                   {
                       s.Node(
                           "ignis fire resistance trigger",
                           [](PlayerbotAI* botAI) -> Trigger*
                           { return new BossFireResistanceTrigger(botAI, "ignis the furnace master"); },
                           "ignis fire resistance action",
                           [](PlayerbotAI* botAI) -> Action*
                           { return new BossFireResistanceAction(botAI, "ignis the furnace master"); },
                           ACTION_RAID);
                   });

    RaidRowBuilder rows(e);
    rows.Node("ignis scorched ground trigger", When(&PatchToFlee), "ignis scorched ground action",
              FleeFrom(&PatchToFlee), ACTION_RAID + 2);
    rows.Node("ignis main tank position trigger", When(&MainTankOffSpot), "ignis main tank position action",
              Walk(&DragToSpot), ACTION_RAID + 4);
    rows.Node("ignis construct tank trigger", When(&ConstructToKite), "ignis construct tank action", Kite(),
              ACTION_RAID + 4);
    rows.Node("ignis attack brittle construct trigger", When(&BrittlePick), "ignis attack brittle construct action",
              Tank(&ShatterBrittle), ACTION_RAID + 3);
    rows.Node("ignis attack boss trigger", When(&BossPick), "ignis attack boss action", Tank(&AttackBoss),
              ACTION_RAID + 0.5f);
    rows.Node("ignis molten construct avoid trigger", When(&MoltenToFlee), "ignis molten construct avoid action",
              FleeFrom(&MoltenToFlee), ACTION_EMERGENCY);
    rows.Node("ignis slag pot heal trigger", When(&SlagPotPatient), "ignis slag pot heal action", Do(&HealSlagPot),
              ACTION_EMERGENCY + 1);
    rows.Node("ignis flame jets trigger", When(&CastsIntoJets), "ignis flame jets hold cast action",
              Do(&StopLateCast), ACTION_EMERGENCY + 2);

    e.Exclusive("ignis", Role::Any, Rule<&RidesSlagPot>);
    e.Block("ignis", Role::Any, Rule<&IsPlacedTank>, Family::AvoidAoe, {"ignis scorched ground action"});
    e.Block("ignis tank movement", Role::Any, Rule<&IsHeldTank>,
            Family::Reach | Family::ReachHeal | Family::Charge | Family::Follow | Family::Flee);
    e.Block("ignis tank face hold", Role::Tank, Rule<&LeavesHisFacing>, Family::TankFace);
    e.Block("ignis fire behind guard", Role::Melee, Rule<&BehindMeetsFire>, Family::SetBehind);
    e.Block("ignis melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});
    e.OwnTargeting("ignis disable default targeting", Role::Any, Rule<&Engaged>,
                   Family::DpsAssist | Family::TankAssist | Family::AttackRti);
    e.Multiplier<RaidVeto>(Family::Spell, "ignis flame jets hold cast", &VetoLateCast);

    e.Tick(&TickIgnis);
}
}

EncounterDefinition const& UldIgnisDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_IGNIS, BossStateGate, &DefineIgnis);
    return definition;
}
