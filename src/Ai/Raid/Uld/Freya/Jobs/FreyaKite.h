/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYAKITE_H
#define PLAYERBOTS_ULDFREYAKITE_H

#include "FreyaCommon.h"

namespace UldFreya
{
Unit* GetFreyaSnaplasherToKite(PlayerbotAI* botAI);

float GetFreyaSnaplasherKiteReach(Unit* snaplasher, Player* bot, float margin);

bool IsFreyaKiteDue(PlayerbotAI* botAI, Player* bot);
}

#endif
