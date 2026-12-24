/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "FreyaTriggers.h"

#include "GameObject.h"
#include "Object.h"
#include "PlayerbotAI.h"
#include "PlayerbotAIConfig.h"
#include "Playerbots.h"
#include "RaidTankDefensive.h"
#include "FreyaArmy.h"
#include "FreyaDefensives.h"
#include "FreyaHazards.h"
#include "FreyaHealing.h"
#include "FreyaKite.h"
#include "FreyaLashers.h"
#include "FreyaRoots.h"
#include "FreyaSpores.h"
#include "FreyaTanks.h"
#include "FreyaTargets.h"
#include "FreyaTremor.h"
#include "UldScripts.h"
#include "EncounterHelpers.h"
#include "ScriptedCreature.h"
#include "SharedDefines.h"
#include "Trigger.h"
#include "Vehicle.h"
#include <MovementActions.h>
#include <FollowMasterStrategy.h>

using namespace EncounterHelpers;
using namespace UldFreya;

bool FreyaNearNatureBombTrigger::IsActive()
{
    return IsFreyaNearNatureBombDue(botAI, bot);
}

bool FreyaTankNatureBombTrigger::IsActive()
{
    return IsFreyaTankNatureBombDue(botAI, bot);
}

bool FreyaSetDpsPriorityTrigger::IsActive()
{
    return IsFreyaDpsPriorityDue(botAI, bot);
}

bool FreyaTankAddsTrigger::IsActive()
{
    return IsFreyaTankAddsDue(botAI, bot);
}

bool FreyaKiteSnaplasherTrigger::IsActive()
{
    return IsFreyaKiteDue(botAI, bot);
}

bool FreyaAddTankDefensiveTrigger::IsActive()
{
    return IsFreyaAddTankDefensiveDue(botAI, bot);
}

bool FreyaAddTankExternalTrigger::IsActive()
{
    return IsFreyaAddTankExternalDue(botAI, bot);
}

bool FreyaRedirectThreatTrigger::IsActive()
{
    return IsFreyaRedirectThreatDue(botAI, bot);
}

bool FreyaMoveToHealingSporeTrigger::IsActive()
{
    return IsFreyaHealingSporeDue(botAI, bot);
}

bool FreyaBreakIronRootsTrigger::IsActive()
{
    return IsFreyaRooted(bot);
}

bool FreyaFreeRootedAllyTrigger::IsActive()
{
    return IsFreyaFreeRootedDue(botAI, bot);
}

bool FreyaDodgeUnstableSunBeamTrigger::IsActive()
{
    return IsFreyaUnstableSunBeamDue(botAI, bot);
}

bool FreyaLasherAboutToBlowTrigger::IsActive()
{
    return IsFreyaLasherBlowDue(botAI, bot);
}

bool FreyaRangedCampTrigger::IsActive()
{
    return IsFreyaRangedCampDue(botAI, bot);
}

bool FreyaReachHeldPackTrigger::IsActive()
{
    return IsFreyaHeldPackReachDue(botAI, bot);
}

bool FreyaReachGiftTrigger::IsActive()
{
    return IsFreyaGiftReachDue(botAI, bot);
}

bool FreyaReachLasherTankTrigger::IsActive()
{
    return IsFreyaTankHealWalkDue(botAI, bot);
}

bool FreyaFrostNovaLashersTrigger::IsActive()
{
    return IsFreyaFrostNovaDue(botAI, bot);
}

bool FreyaTrapLashersTrigger::IsActive()
{
    return IsFreyaLasherTrapDue(botAI, bot);
}

bool FreyaArmyWalkTrigger::IsActive()
{
    return IsFreyaArmyWalkDue(botAI, bot);
}

bool FreyaSummonArmyTrigger::IsActive()
{
    return IsFreyaSummonArmyDue(botAI, bot);
}

bool FreyaGroundTremorHoldCastTrigger::IsActive()
{
    return IsFreyaGroundTremorHoldDue(botAI, bot);
}

bool FreyaNaturesFuryBailTrigger::IsActive()
{
    return IsFreyaNaturesFuryBailDue(botAI, bot);
}

bool FreyaStepOutOfSunbeamTrigger::IsActive()
{
    return IsFreyaSunbeamStepDue(botAI, bot);
}

bool FreyaTankHoldFreyaTrigger::IsActive()
{
    return IsFreyaTankHoldDue(botAI, bot);
}
