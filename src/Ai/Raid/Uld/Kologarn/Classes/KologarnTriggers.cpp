/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "KologarnTriggers.h"

#include "KologarnCommon.h"
#include "KologarnEyebeam.h"
#include "KologarnRubble.h"
#include "KologarnTanks.h"
#include "KologarnTargets.h"
#include "Player.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"

using namespace UldKologarn;

bool KologarnBodyTankTrigger::IsActive() { return IsKologarnBodyTankDue(botAI, bot); }

bool KologarnOffTankTrigger::IsActive() { return IsKologarnOffTankDue(botAI, bot); }

bool KologarnRubbleTankTrigger::IsActive() { return IsKologarnRubbleTankDue(botAI, bot); }

bool KologarnDpsTargetTrigger::IsActive() { return IsKologarnDpsTargetDue(botAI, bot); }

bool KologarnSmashSwapTrigger::IsActive() { return IsKologarnSmashSwapDue(botAI, bot); }

bool KologarnBodyUncoveredTrigger::IsActive() { return IsKologarnBodyUncoveredDue(botAI, bot); }

bool KologarnFallFromFloorTrigger::IsActive()
{
    if (!GetKologarn(botAI))
        return false;

    return bot->GetPositionZ() < ULDUAR_KOLOGARN_AXIS_Z_PATHING_ISSUE_DETECT;
}

bool KologarnRubbleSlowdownTrigger::IsActive() { return IsKologarnRubbleSlowdownDue(botAI, bot); }

bool KologarnEyebeamTrigger::IsActive() { return IsKologarnEyebeamDue(botAI, bot); }
