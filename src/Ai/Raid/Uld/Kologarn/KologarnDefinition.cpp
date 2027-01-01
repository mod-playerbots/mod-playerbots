/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "BossAuraActions.h"
#include "BossAuraTriggers.h"
#include "BossResistanceMultipliers.h"
#include "KologarnEyebeam.h"
#include "KologarnTanks.h"
#include "KologarnTargets.h"
#include "Strategy.h"
#include "UldDefinitions.h"
#include "UldEncounterGate.h"

using namespace UldKologarn;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
constexpr float ULDUAR_KOLOGARN_NEAR_RADIUS = 159.0f;

bool OwnsTargets(PlayerbotAI* botAI)
{
    return botAI->GetState() != BOT_STATE_NON_COMBAT && Engaged(botAI->GetBot());
}

bool NearKologarn(Player* bot)
{
    return bot->GetExactDist((ULDUAR_KOLOGARN_WALKWAY_X_MIN + ULDUAR_KOLOGARN_WALKWAY_X_MAX) / 2.0f,
                             ULDUAR_KOLOGARN_WALKWAY_Y_MIDDLE, ULDUAR_KOLOGARN_WALKWAY_Z) <=
           ULDUAR_KOLOGARN_NEAR_RADIUS;
}

bool BelowWalkway(Player* bot)
{
    return bot->GetPositionZ() < ULDUAR_KOLOGARN_AXIS_Z_PATHING_ISSUE_DETECT && ViewOf(bot).kologarn;
}

bool ReturnToWalkway(Player* bot)
{
    if (!BelowWalkway(bot))
        return false;

    bot->NearTeleportTo(1764.3749f, -24.02903f, 448.0f, 0.00087690353f);
    return true;
}

void DefineKologarn(EncounterBuilder& e)
{
    RaidRowBuilder rows(e);
    rows.Node("kologarn body tank trigger", When(&BodyTankDue), "kologarn body tank action", CloseIn(&BodyTankDue),
              ACTION_RAID);
    rows.Node("kologarn off tank trigger", When(&OffTankPick), "kologarn off tank action", Tank(&Take<&OffTankPick>),
              ACTION_RAID);
    rows.Node("kologarn dps target trigger", When(&DpsPick), "kologarn dps target action", Tank(&Take<&DpsPick>),
              ACTION_RAID);
    rows.Node("kologarn rubble tank trigger", When(&RubbleToHold), "kologarn rubble tank action", Tank(&HoldRubble),
              ACTION_RAID + 1);
    rows.Node("kologarn rubble slowdown trigger", When(&FrostTrapDue), "kologarn rubble slowdown action",
              Cast("frost trap", &NearestRubble), ACTION_RAID);
    rows.Node("kologarn smash swap trigger", When(&SmashSwapDue), "kologarn smash swap action", Tank(&SwapOntoBody),
              ACTION_RAID + 2);

    e.BetweenPulls(Rule<&NearKologarn>,
                   [](EncounterBuilder& s)
                   {
                       s.Node(
                           "kologarn nature resistance trigger",
                           [](PlayerbotAI* botAI) -> Trigger*
                           { return new BossNatureResistanceTrigger(botAI, "kologarn"); },
                           "kologarn nature resistance action",
                           [](PlayerbotAI* botAI) -> Action*
                           { return new BossNatureResistanceAction(botAI, "kologarn"); },
                           ACTION_RAID);
                       RaidRowBuilder rows(s);
                       rows.Node("kologarn fall from floor trigger", When(&BelowWalkway),
                                 "kologarn fall from floor action", Do(&ReturnToWalkway), ACTION_RAID + 1);
                   });

    rows.Node("kologarn body uncovered trigger", When(&BodyUncovered), "kologarn body uncovered action",
              CloseIn(&BodyUncovered), ACTION_EMERGENCY + 1);
    rows.Node(
        "kologarn eyebeam trigger", When(&EyebeamDue), "kologarn eyebeam action",
        [](PlayerbotAI* botAI, std::string const& name) { return new KologarnEyebeamAction(botAI, name); },
        ACTION_EMERGENCY);

    e.OwnTargeting("kologarn disable automatic targeting", Role::Any, &OwnsTargets,
                   Family::DpsAssist | Family::TankAssist | Family::DebuffOnAttacker);
    e.Block("kologarn loose rubble hold", Role::Tank, Rule<&WaitsForLooseRubble>, 0, {"reach melee"});
    e.Block("kologarn melee spell walk hold", Role::Melee, [](PlayerbotAI*) { return true; }, 0, {"reach spell"});
    e.Exclusive("kologarn", Role::Any, Rule<&RidesStoneGrip>);
    e.BetweenPulls(Rule<&NearKologarn>, [](EncounterBuilder& s)
                   { s.Multiplier<BossNatureAspectHoldMultiplier>(Family::Spell, "kologarn"); });
}
}

EncounterDefinition const& UldKologarnDefinition()
{
    static EncounterDefinition const definition(ULD_BOSS_KOLOGARN, BossStateGate, &DefineKologarn);
    return definition;
}
