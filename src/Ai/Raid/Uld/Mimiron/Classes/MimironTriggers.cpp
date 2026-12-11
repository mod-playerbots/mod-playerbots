/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "MimironTriggers.h"

#include "EncounterHelpers.h"
#include "MimironApproach.h"
#include "MimironBuffs.h"
#include "MimironCore.h"
#include "MimironDodges.h"
#include "MimironHandover.h"
#include "MimironHazards.h"
#include "MimironSpread.h"
#include "MimironTanks.h"
#include "MimironTargets.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"

using namespace EncounterHelpers;
using namespace UldMimiron;

bool MimironResetEncounterStateTrigger::IsActive() { return IsMimironDisperseResetDue(botAI, bot); }

bool MimironShockBlastTrigger::IsActive() { return IsMimironShockBlastDue(botAI, bot); }

bool MimironUnreachableTrigger::IsActive() { return GetMimironUnreachableMech(botAI, bot) != nullptr; }

bool MimironPhase1PositioningTrigger::IsActive() { return IsMimironPhase1DisperseDue(botAI, bot); }

bool MimironP3Wx2LaserBarrageTrigger::IsActive() { return IsMimironBarrageUp(botAI); }

bool MimironArcSpreadTrigger::IsActive() { return IsMimironSpreadWalkDue(botAI, bot); }

bool MimironOpeningPocketTrigger::IsActive() { return IsMimironOpeningPocketDue(botAI, bot); }

bool MimironAerialCommandUnitTrigger::IsActive() { return IsMimironAcuMarkDue(botAI, bot); }

bool MimironRocketStrikeTrigger::IsActive() { return IsMimironRocketDodgeDue(botAI, bot); }

bool MimironPhase4FocusTrigger::IsActive() { return IsMimironPhase4FocusDue(botAI, bot); }

bool MimironProximityMineTrigger::IsActive() { return IsMimironMineDodgeDue(botAI, bot); }

bool MimironBombBotTrigger::IsActive()
{
    return GetMimironBombBotBlast(botAI, bot, ULDUAR_MIMIRON_BOMB_BOT_BLAST_CLEARANCE).valid;
}

bool MimironBombBotTauntTrigger::IsActive()
{
    return ClassTauntReady(botAI) && GetMimironBombBotToTaunt(botAI, bot) != nullptr;
}

bool MimironJunkBotTauntTrigger::IsActive()
{
    return ClassTauntReady(botAI) && GetMimironJunkBotTaunt(botAI, bot) != nullptr;
}

bool MimironJunkBotHoldTrigger::IsActive() { return IsMimironJunkBotHoldDue(botAI, bot); }

bool MimironBombTankHoldTrigger::IsActive() { return IsMimironBombTankHoldDue(botAI, bot); }

bool MimironBombTankFormTrigger::IsActive() { return IsMimironBombTankFormDue(botAI, bot); }

bool MimironApproachTargetTrigger::IsActive() { return IsMimironTargetApproachDue(botAI, bot); }

bool MimironDodgeFlamesTrigger::IsActive() { return IsMimironFlamesDodgeDue(botAI, bot); }

bool MimironFireBotTrigger::IsActive() { return IsMimironFireBotDodgeDue(botAI, bot); }

bool MimironFrostBombTrigger::IsActive() { return IsMimironFrostBombDodgeDue(botAI); }

bool MimironPlasmaBlastDefensiveTrigger::IsActive() { return IsMimironPlasmaDefensiveDue(botAI, bot); }

bool MimironRedirectThreatTrigger::IsActive() { return IsMimironRedirectDue(botAI, bot); }

bool MimironMagneticCoreTrigger::IsActive() { return IsMimironCoreRunDue(botAI, bot); }

bool MimironPetControlTrigger::IsActive() { return IsMimironPetControlDue(botAI, bot); }

bool MimironFrostResistanceTrigger::IsActive() { return IsMimironFrostResistanceDue(botAI, bot); }

bool MimironSlowBombBotTrigger::IsActive() { return IsMimironBombBotSnareDue(botAI, bot); }

bool MimironSetDpsPriorityTrigger::IsActive() { return IsMimironDpsPriorityDue(botAI, bot); }
