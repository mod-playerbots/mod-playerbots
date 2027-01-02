/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "NorthrendBeastsActions.h"

#include "NorthrendBeastsTargets.h"

using namespace TrialOfTheCrusaderHelpers;
using namespace ToCNorthrendBeasts;

bool NorthrendBeastsDpsTargetAction::Execute(Event /*event*/)
{
    return AttackDirect(GetBeastsDpsTarget(botAI));
}
