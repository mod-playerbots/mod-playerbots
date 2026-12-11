/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAROOTS_H
#define PLAYERBOTS_ULDFREYAROOTS_H

#include "FreyaCommon.h"

namespace UldFreya
{
bool IsFreyaRooted(Unit* unit);

uint32 GetFreyaHazardsUnder(PlayerbotAI* botAI, Unit* unit, Position* centre = nullptr);

Player* GetFreyaRootedAllyToFree(PlayerbotAI* botAI);

bool IsFreyaFreeRootedDue(PlayerbotAI* botAI, Player* bot);
}

#endif
