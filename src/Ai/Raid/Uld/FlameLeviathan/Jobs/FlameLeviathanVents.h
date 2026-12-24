/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANVENTS_H
#define PLAYERBOTS_ULDFLAMELEVIATHANVENTS_H

#include "FlameLeviathanState.h"

namespace UldFlameLeviathan
{
void ElectVentReserve(FlameLeviathanState& state, Player* bot, Unit* boss);
bool FlameLeviathanIsVentInterrupter(PlayerbotAI* botAI, Player* bot);
uint32 FlameLeviathanMsToNextVent(Player* bot, Unit* boss);
bool FlameLeviathanVentWindowOpen(Player* bot, Unit* boss);
bool FlameLeviathanIsVentReserve(Player* bot);
bool FlameLeviathanVentShotDue(PlayerbotAI* botAI, Player* bot);
}

#endif
