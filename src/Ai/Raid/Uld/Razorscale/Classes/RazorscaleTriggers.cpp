/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "RazorscaleTriggers.h"

#include "RazorscaleHarpoons.h"
#include "RazorscaleHazards.h"
#include "RazorscalePositions.h"
#include "RazorscaleTanks.h"
#include "RazorscaleTargets.h"

using namespace UldRazorscale;

bool RazorscaleFlyingAloneTrigger::IsActive()
{
    return IsRazorscaleFlyingAlone(botAI);
}

bool RazorscaleDevouringFlamesTrigger::IsActive()
{
    return IsRazorscaleDevouringFlameUp(botAI);
}

bool RazorscaleAvoidSentinelTrigger::IsActive()
{
    return IsRazorscaleSentinelUp(botAI);
}

bool RazorscaleAvoidWhirlwindTrigger::IsActive()
{
    return IsRazorscaleSentinelWhirling(botAI);
}

bool RazorscaleGroundedTrigger::IsActive()
{
    return IsRazorscaleLanded(botAI);
}

bool RazorscaleHarpoonAvailableTrigger::IsActive()
{
    return IsRazorscaleHarpoonDue(botAI, bot);
}

bool RazorscaleFuseArmorTrigger::IsActive()
{
    return IsRazorscaleFuseArmorSwapDue(botAI, bot);
}

bool RazorscaleKillTargetTrigger::IsActive()
{
    return IsRazorscaleKillTargetDue(botAI, bot);
}

bool RazorscalePetControlTrigger::IsActive()
{
    return IsRazorscalePetControlDue(botAI, bot);
}

bool RazorscaleFlameBreathTrigger::IsActive()
{
    return IsRazorscaleInFlameBreath(botAI, bot);
}
