/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IcehowlMultipliers.h"

#include <string>

#include "AttackAction.h"
#include "GenericSpellActions.h"
#include "MovementActions.h"
#include "Playerbots.h"
#include "ReachTargetActions.h"
#include "IcehowlActions.h"
#include "JormungarsActions.h"
#include "ToCEncounterGate.h"
#include "IcehowlBreath.h"
#include "IcehowlCharge.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCNorthrendBeasts;

namespace
{
bool CompetesWithChargeDodge(Action* action)
{
    if (dynamic_cast<MovementAction*>(action))
        return !dynamic_cast<AttackAction*>(action) && !dynamic_cast<IcehowlClearChargePathAction*>(action) &&
               !dynamic_cast<NorthrendWormsLeavePoolAction*>(action) &&
               !dynamic_cast<NorthrendWormsRepositionAction*>(action);

    if (!dynamic_cast<CastSpellAction*>(action))
        return false;

    if (dynamic_cast<CastReachTargetSpellAction*>(action))
        return true;

    std::string const name = action->getName();
    return name == "blink" || name == "disengage";
}
}

float IcehowlChargeGuardMultiplier::GetValue(Action* action)
{
    if (!_competes.Get(action, [action] { return CompetesWithChargeDodge(action); }))
        return 1.0f;

    if (!ToCEncounterIsLive(botAI, ToCEncounter::NorthrendBeasts))
        return 1.0f;

    return IcehowlChargeCycleActive(botAI) ? 0.0f : 1.0f;
}

float IcehowlBreathSpreadGuardMultiplier::GetValue(Action* action)
{
    if (!dynamic_cast<CombatFormationMoveAction*>(action))
        return 1.0f;

    if (!ToCEncounterIsLive(botAI, ToCEncounter::NorthrendBeasts))
        return 1.0f;

    return HasIcehowlBreathSlot(botAI) ? 0.0f : 1.0f;
}
