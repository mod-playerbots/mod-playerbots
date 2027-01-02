/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "ToCDefinitions.h"

#include "PlayerbotAI.h"
#include "Strategy.h"
#include "ToCStagingActions.h"
#include "ToCEncounterGate.h"
#include "ToCStagingHelpers.h"
#include "ToCStagingTriggers.h"

using namespace TrialOfTheCrusaderHelpers;

namespace Family = RaidEncounterRules::Family;
namespace Role = RaidEncounterRules::Role;

namespace
{
void DefineStaging(EncounterBuilder& e)
{
    e.Node<ToCStagingStandTrigger, ToCMoveToStagingStandAction>(ACTION_RAID);

    e.Block("toc staging hold", Role::Any, IsToCStagingHeld,
            Family::Follow | Family::CombatFormationMove | Family::SetBehind | Family::TankFace | Family::RearFlank |
                Family::MoveRandom | Family::TankAssist | Family::DpsAssist,
            {"return to stay position", "return"});
    e.Block("toc staging rest guard", Role::Any, IsToCStagingRestHeld, 0, {"eat", "drink"});
    e.Block("toc staging tank form guard", Role::Tank, IsToCStagingHeld, 0, {"caster form"});
}
}

EncounterDefinition const& ToCStagingDefinition()
{
    static EncounterDefinition const definition(static_cast<uint32>(ToCEncounter::None), ToCRaidWideGate,
                                                &DefineStaging);
    return definition;
}
