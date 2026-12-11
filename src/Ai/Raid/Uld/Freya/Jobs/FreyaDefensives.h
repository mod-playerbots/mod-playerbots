/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFREYADEFENSIVES_H
#define PLAYERBOTS_ULDFREYADEFENSIVES_H

#include "FreyaCommon.h"

namespace UldFreya
{
Player* GetFreyaStackedSnaplasherTank(FreyaWaveState const& state);

bool IsFreyaAddTankDefensiveHeld(PlayerbotAI* botAI);

bool IsFreyaAddTankExternalHeld(PlayerbotAI* botAI);

bool HasFreyaTankExternal(Player* tank, uint32 forMs = 0);

bool IsFreyaAddTankCovered(Player* tank);

char const* GetFreyaTankExternal(PlayerbotAI* botAI, Player*& tank);

bool IsFreyaAddTankDefensiveDue(PlayerbotAI* botAI, Player* bot);
bool IsFreyaAddTankExternalDue(PlayerbotAI* botAI, Player* bot);
}

#endif
