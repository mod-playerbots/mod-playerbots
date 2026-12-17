/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "HoRTriggers.h"
#include "HoRActions.h"
#include "Playerbots.h"

bool HorEscapeTrigger::IsActive() { return HorEscapeActive(botAI); }

bool HorInterruptAoeTrigger::IsActive() { return HorFindAoeCaster(botAI) != nullptr; }
