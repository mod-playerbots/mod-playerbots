/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "XT002Triggers.h"

#include "XT002Formation.h"
#include "XT002Hazards.h"
#include "XT002Healing.h"
#include "XT002Tanks.h"
#include "XT002Targets.h"
#include "XT002Threat.h"

using namespace UldXT002;

bool XT002DebuffCarrierTrigger::IsActive() { return IsXT002DebuffCarrierDue(botAI, bot); }

bool XT002AvoidHazardTrigger::IsActive() { return IsXT002HazardDodgeDue(botAI, bot); }

bool XT002RaidPositionTrigger::IsActive() { return IsXT002FormationWalkDue(botAI, bot); }

bool XT002BombHealTrigger::IsActive() { return IsXT002BombHealWalkDue(bot); }

bool XT002BombCarrierHealTrigger::IsActive() { return IsXT002BombCarrierHealDue(bot); }

bool XT002SetDpsPriorityTrigger::IsActive() { return IsXT002DpsPriorityDue(botAI); }

bool XT002PummellerTauntTrigger::IsActive() { return IsXT002PummellerTauntDue(botAI, bot); }

bool XT002RedirectThreatTrigger::IsActive() { return IsXT002RedirectDue(botAI, bot); }

bool XT002HolderBuffTrigger::IsActive() { return IsXT002HolderBuffDue(botAI, bot, classId, spell, strategy); }
