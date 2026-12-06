/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "AuriayaTriggers.h"

#include "GameObject.h"
#include "Object.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "AuriayaCommon.h"
#include "AuriayaPositions.h"
#include "AuriayaTanks.h"
#include "AuriayaTargets.h"
#include "UldScripts.h"
#include "EncounterHelpers.h"
#include "ScriptedCreature.h"
#include "SharedDefines.h"
#include "Trigger.h"
#include "Vehicle.h"
#include <MovementActions.h>
#include <FollowMasterStrategy.h>

#include <cmath>

using namespace UldAuriaya;

bool AuriayaFallFromFloorTrigger::IsActive()
{
    return bot->GetPositionZ() < ULDUAR_AURIAYA_AXIS_Z_PATHING_ISSUE_DETECT && AuriayaEncounterActive(botAI);
}

bool AuriayaSeepingEssenceTrigger::IsActive()
{
    return IsInAuriayaPool(bot) && AuriayaEncounterActive(botAI);
}

bool AuriayaRaidPositionTrigger::IsActive() { return IsAuriayaRaidPositionDue(botAI, bot); }

bool AuriayaSetDpsPriorityTrigger::IsActive() { return IsAuriayaSetDpsPriorityDue(botAI, bot); }

bool AuriayaSentryTauntTrigger::IsActive() { return IsAuriayaSentryTauntDue(botAI, bot); }

bool AuriayaOffTankTargetTrigger::IsActive() { return IsAuriayaOffTankTargetDue(botAI, bot); }

bool AuriayaMainTankSentryTrigger::IsActive() { return IsAuriayaMainTankSentryDue(botAI, bot); }
