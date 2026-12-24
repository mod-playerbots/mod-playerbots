/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#ifndef PLAYERBOTS_ULDFLAMELEVIATHANTARGETS_H
#define PLAYERBOTS_ULDFLAMELEVIATHANTARGETS_H

#include "FlameLeviathanCommon.h"

namespace UldFlameLeviathan
{
Unit* FlameLeviathanFrozenVehicle(Player* bot, Unit* from, float minRange, float maxRange);
Unit* FlameLeviathanBestAdd(PlayerbotAI* botAI, Unit* from, float minRange, float maxRange, float splash,
                            Position const* around = nullptr, float aroundRadius = 0.0f);
bool FlameLeviathanCrateTaken(Player* bot, Unit* crate);
Unit* FlameLeviathanMechanolift(PlayerbotAI* botAI);
Unit* FlameLeviathanWeaponTarget(PlayerbotAI* botAI, Player* bot, Unit* vehicleBase);
Unit* FlameLeviathanBestAdd(FlameLeviathanSight& sight, Unit* from, float minRange, float maxRange, float splash,
                            Position const* around = nullptr, float aroundRadius = 0.0f);
Unit* FlameLeviathanMechanolift(FlameLeviathanSight& sight);
Unit* FlameLeviathanWeaponTarget(FlameLeviathanSight& sight, Player* bot, Unit* vehicleBase);
}

#endif
