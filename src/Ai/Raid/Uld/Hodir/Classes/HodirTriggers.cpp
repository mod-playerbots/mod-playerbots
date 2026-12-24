/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HodirTriggers.h"

#include "HodirBuffs.h"
#include "HodirIcicles.h"
#include "HodirShed.h"
#include "HodirStands.h"
#include "HodirStorm.h"
#include "HodirTanks.h"
#include "HodirTargets.h"
#include "HodirThreat.h"

using namespace UldHodir;

bool HodirBitingColdTrigger::IsActive() { return IsHodirBitingColdUp(botAI, bot); }

bool HodirNearSnowpackedIcicleTrigger::IsActive() { return IsHodirShelterWalkDue(botAI, bot); }

bool HodirFrostResistanceTrigger::IsActive() { return IsHodirFrostResistanceDue(botAI, bot); }

bool HodirIcicleDodgeTrigger::IsActive() { return IsHodirIcicleDodgeDue(botAI, bot); }

bool HodirRaidPositionTrigger::IsActive() { return IsHodirStandWalkDue(botAI, bot); }

bool HodirSetDpsPriorityTrigger::IsActive() { return IsHodirDpsPriorityDue(botAI, bot); }

bool HodirFrozenBlowsSwapTrigger::IsActive() { return IsHodirFrozenBlowsSwapDue(botAI, bot); }

bool HodirTankDefensiveTrigger::IsActive() { return GetHodirTankDefensive(botAI, bot) != 0; }

bool HodirRedirectThreatTrigger::IsActive() { return IsHodirRedirectDue(botAI, bot); }

bool HodirThreatStepOutTrigger::IsActive() { return IsHodirThreatStepOutDue(botAI, bot); }

bool HodirSpreadStormCloudTrigger::IsActive() { return IsHodirStormCloudSpreadDue(botAI, bot); }

bool HodirCollectStormPowerTrigger::IsActive() { return IsHodirStormCollectDue(botAI, bot); }
