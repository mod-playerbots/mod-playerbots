/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANFUEL_H
#define PLAYERBOTS_ULDFLAMELEVIATHANFUEL_H

#include "FlameLeviathanState.h"

class Aura;

namespace UldFlameLeviathan
{
bool IsFuelledForThrow(Unit* demolisher);
bool HasCrateRoom(FlameLeviathanState const& state, Player* gunner, Unit* demolisher);
bool WantsCrate(FlameLeviathanState const& state, Player* driver);
std::vector<Player*> CratesOwedTo(FlameLeviathanState const& state, Player* bot, Unit* demolisher);
uint32 PyriteReserve(Unit* demolisher, Unit* boss);
Aura* TrackBarrels(Player* driver, Unit* boss);
bool PyriteRunsOut(Player* driver, Aura* own);
bool IsBarrelReady(Unit* demolisher);
bool BarrelCostsBoost(Player* driver);
}

#endif
