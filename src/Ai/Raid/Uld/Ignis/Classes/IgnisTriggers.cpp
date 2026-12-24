/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "IgnisTriggers.h"

#include "IgnisHazards.h"
#include "IgnisHealing.h"
#include "IgnisKite.h"
#include "IgnisTanks.h"
#include "IgnisTargets.h"

using namespace UldIgnis;

bool IgnisScorchedGroundTrigger::IsActive() { return IsIgnisScorchedGroundDodgeDue(botAI, bot); }

bool IgnisMainTankPositionTrigger::IsActive() { return IsIgnisMainTankMoveDue(botAI, bot); }

bool IgnisConstructTankTrigger::IsActive() { return IsIgnisConstructTankDue(botAI, bot); }

bool IgnisAttackBrittleConstructTrigger::IsActive() { return IsIgnisBrittleAttackDue(botAI, bot); }

bool IgnisAttackBossTrigger::IsActive() { return IsIgnisBossAttackDue(botAI, bot); }

bool IgnisMoltenConstructAvoidTrigger::IsActive() { return IsIgnisMoltenAvoidDue(botAI, bot); }

bool IgnisFlameJetsTrigger::IsActive() { return IsIgnisFlameJetsHoldDue(botAI, bot); }

bool IgnisSlagPotHealTrigger::IsActive() { return IsIgnisSlagPotHealDue(botAI, bot); }
