/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDKOLOGARNTANKS_H
#define PLAYERBOTS_ULDKOLOGARNTANKS_H

#include "KologarnCommon.h"

namespace UldKologarn
{
uint8 GetKologarnCrunchArmorStacks(Unit const* unit);

Unit* GetKologarnOffTankTarget(PlayerbotAI* botAI, Player* bot);

bool IsKologarnBodyTankDue(PlayerbotAI* botAI, Player* bot);
bool IsKologarnOffTankDue(PlayerbotAI* botAI, Player* bot);
bool IsKologarnSmashSwapDue(PlayerbotAI* botAI, Player* bot);
bool IsKologarnBodyUncoveredDue(PlayerbotAI* botAI, Player* bot);
}

#endif
