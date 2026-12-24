/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYATANKS_H
#define PLAYERBOTS_ULDFREYATANKS_H

#include "FreyaCommon.h"

namespace UldFreya
{
Unit* GetFreyaTankTarget(PlayerbotAI* botAI, FreyaWaveState const& state, Unit* currentTarget);

Player* GetFreyaLooseLasherVictim(Unit* lasher);

bool TryFreyaLasherPickup(PlayerbotAI* botAI, FreyaWaveState const& state);

Player* GetFreyaRedirectTank(PlayerbotAI* botAI, Player* bot, Unit*& dumpTarget);

bool IsFreyaTankAddsDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaRedirectThreatDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaTankHoldDue(PlayerbotAI* botAI, Player* bot);
}

#endif
