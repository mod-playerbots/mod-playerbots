/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ToCDefinitions.h"

#include "PlayerbotAI.h"
#include "GormokState.h"
#include "IcehowlState.h"
#include "JormungarsState.h"
#include "ToCEncounterGate.h"
#include "JormungarsMoves.h"
#include "NorthrendBeastsState.h"
#include "NorthrendBeastsTanks.h"
#include "NorthrendBeastsTargets.h"
#include "NorthrendBeastsMultipliers.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCNorthrendBeasts;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
bool BeastsDpsTargetOwned(PlayerbotAI* botAI) { return GetBeastsDpsTarget(botAI) != nullptr; }

bool BeastsTankTargetOwned(PlayerbotAI* botAI)
{
    BeastsTankDuty const duty = GetBeastsTankDuty(botAI);
    return duty != BeastsTankDuty::None && GetBeastOfDuty(botAI, duty) != nullptr;
}

bool GormokEngaged(PlayerbotAI* botAI) { return (GetBeastsStageMask(botAI) & BEASTS_STAGE_GORMOK) != 0; }

bool WormEngaged(PlayerbotAI* botAI) { return (GetBeastsStageMask(botAI) & BEASTS_STAGE_WORMS) != 0; }

void TickBeasts(PlayerbotAI* botAI)
{
    TickNorthrendBeasts(botAI);
    TickIcehowlCharge(botAI);
    TickJormungars(botAI);
    TickIcehowlBreath(botAI);
    TickGormok(botAI);
    TickJormungarsToxinHeals(botAI);
}

void DefineNorthrendBeasts(EncounterBuilder& e)
{
    e.LiveMultiplier<NorthrendBeastsControlTankMovementMultiplier>(Family::AnyMovement);
    e.LiveMultiplier<NorthrendBeastsTauntGuardMultiplier>(Family::Spell);

    e.OwnTargeting("northrend beasts dps target guard", Role::Any, BeastsDpsTargetOwned, Family::DpsAssist);
    e.OwnTargeting("northrend beasts tank target guard", Role::Any, BeastsTankTargetOwned, Family::TankAssist);

    e.Block("northrend worms spot hold", Role::Any, IsWormSpotHeld,
            Family::SetBehind | Family::RearFlank | Family::CombatFormationMove | Family::Follow | Family::Flee |
                Family::RunAway | Family::MoveRandom | Family::Charge | Family::Blink | Family::Disengage,
            {"reach melee", "reach spell"});
    e.Block("northrend worms pool reach guard", Role::Any, WormReachCrossesPool, 0, {"reach melee", "reach spell"});
    e.Block("northrend worms spew reach guard", Role::Any, WormReachIntoSpew, Family::Charge,
            {"reach melee", "reach spell"});
    e.Block("northrend worms follow guard", Role::Any, WormEngaged, Family::Follow);
    e.Block("northrend gormok hand of protection reserve", Role::Any, GormokEngaged, 0,
            {"hand of protection on party"});

    e.Tick(&TickBeasts);
}
}

EncounterDefinition const& ToCNorthrendBeastsDefinition()
{
    static EncounterDefinition const definition(static_cast<uint32>(ToCEncounter::NorthrendBeasts), ToCGate,
                                                &DefineNorthrendBeasts);
    return definition;
}
