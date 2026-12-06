/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_TOCGORMOKTANKS_H
#define PLAYERBOTS_TOCGORMOKTANKS_H

#include "GormokCommon.h"

namespace ToCNorthrendBeasts
{
struct ImpaleResetState;

uint32 GetGormokImpaleStacks(Unit* unit);

Unit* GetGormokSwapTauntTarget(PlayerbotAI* botAI);

bool GormokTankNeedsDefensive(PlayerbotAI* botAI);
Player* GetGormokImpaleResetTarget(PlayerbotAI* botAI);
bool GormokHandOfProtectionToCancel(PlayerbotAI* botAI);
void RefreshImpaleReset(PlayerbotAI* botAI, Map* map, ImpaleResetState& state);
}

#endif
