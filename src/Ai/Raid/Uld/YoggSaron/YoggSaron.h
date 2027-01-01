/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDYOGGSARON_H
#define PLAYERBOTS_ULDYOGGSARON_H

#include "YoggSaronCommon.h"
#include "YoggSaronNova.h"
#include "YoggSaronState.h"

using UldYoggSaron::AppendYoggSaronTargetExclusions;
using UldYoggSaron::NPC_BRAIN;
using UldYoggSaron::NPC_GUARDIAN_OF_YS;
using UldYoggSaron::SPELL_BRAIN_LINK_DAMAGE;
using UldYoggSaron::SPELL_BRAIN_LINK_OK;
using UldYoggSaron::SPELL_SHADOW_NOVA_SARA;
using UldYoggSaron::YoggSaronNoteBrainLinkPair;
using UldYoggSaron::YoggSaronNoteGuardianDeath;

inline uint32 YoggSaronPhase(PlayerbotAI* botAI) { return UldYoggSaron::YoggSaronPhase(botAI->GetBot()); }

#endif
